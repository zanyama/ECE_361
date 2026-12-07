/* main.c: the fuel pump. Replays a scenario file one tick (one second) at a
 * time: set the world, read the sensor and switches, turn what changed into
 * events, run the state machine, drive the lights, record the tick, print a
 * trace line. With --report t0 t1, prints only the report at the end.
 *
 * Skeleton by Claude: the includes, the constants, pump_t, the signatures,
 * main()'s setup and teardown. The function bodies and the loop are mine;
 * the loop ports my HW6 main loop. Claude also wrote the timer fix in
 * run_events, and the 11-30 hardening: parse_time, exit_code (every failure
 * in the loop stops it and still frees the store and aux), and the checks on
 * store_insert, aux_add and the two register writes. On 12-04, at my request,
 * Claude added the aux_sort call after the loop, and the `held` flag that lets
 * a squeeze held through a heat pause carry on pumping (the rule is mine).
 * Also Claude's: the idle_ticks reset on TEMP_OK, the fflush/ferror check on
 * the output, and line_idx (scenario_at's start index). On 12-06 Claude wrote
 * the `sw` check in run_events (two switches in one tick; the rule is mine). */

#include <stdio.h>
#include <stdlib.h>     /* strtoll */
#include <errno.h>      /* errno, ERANGE */
#include <string.h>     /* strcmp */
#include "iom361_r4.h"
#include "scenario.h"   /* from HW6 */
#include "panel.h"      /* from HW6: panel_pressed, panel_released */
#include "sensor.h"
#include "fsm.h"
#include "status.h"
#include "clock.h"
#include "store.h"
#include "aux.h"
#include "report.h"

#define NUM_SWITCHES 3
#define NUM_LEDS     2

/* switch bits (ASSIGNMENT.md, Inputs and outputs) */
#define SW_CARD     (1u << 0)
#define SW_TRIGGER  (1u << 1)
#define SW_HANG_UP  (1u << 2)

/* the rules (ASSIGNMENT.md, Operating rules) */
#define LITERS_PER_TICK      0.5f
#define LITER_LIMIT         40.0f
#define AUTH_TIMEOUT_TICKS  60
#define DONE_TIMEOUT_TICKS   5
#define TEMP_HIGH_C         45.0f    /* above this: too hot */
#define TEMP_OK_C           42.0f    /* at or below this: cool again */

/* the humidity question aux answers at the end of a trace run */
#define RH_QUESTION         70.0f

/* everything the pump remembers from one tick to the next */
typedef struct {
    fsm_state_t state;
    int   pump_on;      /* PUMP lamp (LED bit 0) */
    int   auth_on;      /* AUTH lamp (LED bit 1) */
    int   too_hot;      /* vapor interlock: set above 45.0 C, cleared at or below 42.0 C */
    float liters;       /* pumped in this sale */
    int   idle_ticks;   /* ticks in AUTHORIZED, or PAUSED while cool, without a squeeze */
    int   done_ticks;   /* ticks in COMPLETE */
    int   held;         /* 1 while a squeeze that started pumping is still held down */
} pump_t;

/* prints what failed and returns 1 if rc is nonzero (from HW6) */
static int failed(int rc, const char *what) {
    if (rc != 0) {
        fprintf(stderr, "%s failed: %d\n", what, rc);
        return 1;
    }
    return 0;
}

/* reads a whole decimal number from text into *t. Returns 1 if it worked;
   0 if the text is empty, has anything after the number (e.g. "12x",
   "abc"), or is too big for a number (strtoll sets ERANGE) */
static int parse_time(const char *text, time_t *t) {
    char *end;
    errno = 0;
    long long v = strtoll(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE) {
        return 0;
    }
    *t = (time_t)v;
    return 1;
}

/* the RGB LED value for a state: the colors in SPEC.md */
static uint32_t rgb_for(fsm_state_t s) {
    switch (s) {
        case STATE_IDLE:
            return build_rgb_reg(1,   0,   0, 255);
        case STATE_AUTHORIZED:
            return build_rgb_reg(1, 255, 255,   0);
        case STATE_PUMPING:
            return build_rgb_reg(1,   0, 255,   0);
        case STATE_PAUSED:
            return build_rgb_reg(1, 255,   0,   0);
        case STATE_COMPLETE:
            return build_rgb_reg(1, 255, 255, 255);
        default:
            return build_rgb_reg(0,   0,   0,   0);
    }
}

/* what an action does to the two lamps */
static void apply_action(pump_t *p, fsm_action_t a) {
    switch (a) {
        case ACTION_START_SALE:
            p->auth_on = 1;
            p->liters = 0;
            break;
        case ACTION_MOTOR_ON:
            p->pump_on = 1;
            break;
        case ACTION_MOTOR_OFF:
            p->pump_on = 0;
            break;
        case ACTION_BOTH_OFF:
            p->pump_on = 0;
            p->auth_on = 0;
            break;
        case ACTION_LAMP_OFF:
            p->auth_on = 0;
            break;
        default:
            break;
    }
}

/* sends one event through the state machine */
static void step(pump_t *p, fsm_event_t e) {
    fsm_action_t a;
    fsm_state_t next = fsm_step(p->state, e, &a);
    apply_action(p, a);
    if (next != p->state) {
        p->idle_ticks = 0;
        p->done_ticks = 0;
    }
    p->state = next;
}

/* turns this tick's changes into events, in a fixed order */
static void run_events(pump_t *p, uint32_t switches, uint32_t pressed, uint32_t released, float temp_c) {
    /* the state at the start of the tick. The timers count only whole ticks
       spent in a state, so the tick a state is entered doesn't count:
       COMPLETE always lasts 5 ticks and AUTHORIZED 60, whichever event
       started them (fix by Claude) */
    fsm_state_t was = p->state;

    if (!p->too_hot && temp_c > TEMP_HIGH_C) {
        p->too_hot = 1;
        step(p, EVENT_TEMP_HIGH);
    }
    else if (p->too_hot && temp_c <= TEMP_OK_C) {
        p->too_hot = 0;
        step(p, EVENT_TEMP_OK);
        /* the 60-tick timer starts over when it cools: ticks counted before
           the heat don't carry over, so a vapor pause never ends a sale on
           its own (PAUSED -> PAUSED is no state change, so step() doesn't
           reset it) */
        p->idle_ticks = 0;
        /* pumping was interrupted by heat and the same squeeze is still held:
           carry on pumping, no new squeeze needed. A squeeze made while it
           was hot, or before the sale, never set held, so it still needs a
           new one. */
        if (p->state == STATE_PAUSED && p->held && (switches & SW_TRIGGER) &&
            !(pressed & SW_TRIGGER)) {
            step(p, EVENT_TRIGGER_ON);
        }
    }
    /* the state before the switches. A switch is handled in the state the
       tick started in, so once one switch changes the state, the others this
       tick are ignored: CARD and TRIGGER together from IDLE only authorize
       (the squeeze came before the sale), CARD and HANG_UP together only
       authorize (HANG_UP means nothing in IDLE). Taken after the temperature,
       so a HANG_UP on the tick the heat pauses the pump still counts
       (my rule, 12-06) */
    fsm_state_t sw = p->state;
    if (pressed & SW_CARD) {
        step(p, EVENT_CARD);
    }
    if ((pressed & SW_HANG_UP) && p->state == sw) {
        step(p, EVENT_HANG_UP);
    }
    if ((pressed & SW_TRIGGER) && !p->too_hot && p->state == sw) {
        step(p, EVENT_TRIGGER_ON);
        /* this squeeze started pumping: if the trigger stays down through a
           heat pause, pumping carries on when it is cool again */
        if (p->state == STATE_PUMPING) {
            p->held = 1;
        }
    }
    if (released & SW_TRIGGER) {
        p->held = 0;
        if (p->state == sw) {
            step(p, EVENT_TRIGGER_OFF);
        }
    }
    /* a card swiped while it was already too hot: TEMP_HIGH only fires when
       the temperature crosses 45.0 C, so it never came. Send it now, so the
       sale waits in PAUSED (red) like any other hot sale (fix by Claude) */
    if (p->too_hot && p->state == STATE_AUTHORIZED) {
        step(p, EVENT_TEMP_HIGH);
    }
    if (p->state == STATE_PUMPING) {
        p->liters += LITERS_PER_TICK;
        if (p->liters >= LITER_LIMIT) {
            step(p, EVENT_LIMIT_REACHED);
        }
    }
    else if (p->state == was &&
             (p->state == STATE_AUTHORIZED || (p->state == STATE_PAUSED && !p->too_hot))) {
        p->idle_ticks++;
        if (p->idle_ticks >= AUTH_TIMEOUT_TICKS) {
            step(p, EVENT_AUTH_TIMEOUT);
        }
    }
    /* a switch is handled in the state the tick started in: a card on the
       tick COMPLETE times out was swiped while COMPLETE, so it does nothing
       (my rule, like a card on the AUTH_TIMEOUT tick) */
    else if (p->state == STATE_COMPLETE && was == STATE_COMPLETE) {
        p->done_ticks++;
        if (p->done_ticks >= DONE_TIMEOUT_TICKS) {
            step(p, EVENT_DONE_TIMEOUT);
        }
    }
    /* the sale is over: the next sale needs a new squeeze. Last, so a sale
       that ended in this tick (limit, timeout) is cleared too */
    if (p->state == STATE_IDLE || p->state == STATE_COMPLETE) {
        p->held = 0;
    }
}

/* packs the pump into the status word (your status module) */
static uint32_t make_status(const pump_t *p) {
    status_t s = {
        .pump  = p->pump_on,
        .auth  = p->auth_on,
        .vapor = p->too_hot,
        .state = p->state,
        .valid = 1
    };
    return status_pack(s);
}

int main(int argc, char *argv[]) {
    /* ./pump scenario.txt   or   ./pump scenario.txt --report t0 t1 */
    int report_mode = (argc == 5 && strcmp(argv[2], "--report") == 0);
    if (argc != 2 && !report_mode) {
        fprintf(stderr, "usage: ./pump scenario.txt [--report t0 t1]\n");
        return 1;
    }
    time_t t0 = 0, t1 = 0;
    if (report_mode && (!parse_time(argv[3], &t0) || !parse_time(argv[4], &t1))) {
        fprintf(stderr, "--report needs two Unix timestamps, e.g. --report 1791273600 1791273660\n");
        return 1;
    }

    /* static: the scenario struct is about 16 KB */
    static scenario_t scen;
    int rc = scenario_load(argv[1], &scen);

    if (rc == -1) {
        fprintf(stderr, "%s: cannot open or read\n", argv[1]);
        return 1;
    }

    if (rc != 0) {
        fprintf(stderr, "%s: bad line %d\n", argv[1], rc);
        return 1;
    }

    int io_rc;
    uint32_t *base = iom361_initialize(NUM_SWITCHES, NUM_LEDS, &io_rc);

    if (base == NULL || io_rc != 0) {
        fprintf(stderr, "iom361 initialization failed: %d\n", io_rc);
        return 1;
    }
    iom361_set_display(false);   /* only trace lines on stdout */

    store_t *store = store_create();
    aux_t *aux = aux_create();
    if (store == NULL || aux == NULL) {
        fprintf(stderr, "out of memory\n");
        store_destroy(store);
        aux_destroy(aux);
        return 1;
    }

    pump_t p = {
        .state = STATE_IDLE, .pump_on = 0, .auth_on = 0, .too_hot = 0,
        .liters = 0.0f, .idle_ticks = 0, .done_ticks = 0, .held = 0
    };
    uint32_t before = 0;            /* last tick's switches */
    int last = scen.lines[scen.num_lines - 1].tick;
    int exit_code = 0;              /* 1 once anything in the loop fails */
    int line_idx = 0;               /* the scenario line in force at the last tick */

    /* a failure sets exit_code and breaks, so the store and aux are
       still freed at the end */
    for (int t = 0; t <= last; t++) {
        line_idx = scenario_at(&scen, t, line_idx);   /* continues from last tick's line */
        const scenario_line_t *line = &scen.lines[line_idx];
        _iom361_set_sensor1(line->temp_c, line->rh_pct);
        _iom361_set_switches(line->switches);

        //the reading:
        reading_t r;
        r.timestamp = clock_stamp(scen.start, t);
        if (failed(sensor_read(base, &r.temp_c, &r.rh_pct), "sensor read")) {
            exit_code = 1;
            break;
        }

        // the switches:
        uint32_t switches = iom361_readReg(base, SWITCHES_REG, &io_rc);
        if (failed(io_rc, "switch read")) {
            exit_code = 1;
            break;
        }
        uint32_t pressed  = panel_pressed(switches, before);
        uint32_t released = panel_released(switches, before);
        before = switches;

        run_events(&p, switches, pressed, released, r.temp_c);
        //the outputs:
        uint32_t status = make_status(&p);
        iom361_writeReg(base, LEDS_REG, status & 0x3, &io_rc);
        if (failed(io_rc, "LED write")) {
            exit_code = 1;
            break;
        }
        iom361_writeReg(base, RGB_LED_REG, rgb_for(p.state), &io_rc);
        if (failed(io_rc, "RGB write")) {
            exit_code = 1;
            break;
        }

        // the record: if the store or aux can't take it (out of memory, or a
        // timestamp older than the last one), stop the run instead of losing
        // readings without saying so
        record_t rec = { r, p.state, status };
        if (failed(store_insert(store, &rec), "store insert (out of memory, or time went backwards?)") ||
            failed(aux_add(aux, r.rh_pct), "aux add")) {
            exit_code = 1;
            break;
        }

        // the trace (not in report mode):
        if (!report_mode) {
            char when[CLOCK_BUF_SIZE]; clock_format(r.timestamp, when, sizeof when);
            printf("%s state=%s temp=%.1f rh=%.1f leds=0x%x status=0x%08x\n",
                    when, fsm_state_name(p.state), r.temp_c, r.rh_pct,
                    (unsigned)(status & 0x3), (unsigned)status);
        }
    }

    /* the loop is over and aux is only read below, so sort it once now */
    aux_sort(aux);

    /* a run that stopped early prints no report or summary: it would look
       complete but be missing readings */
    if (exit_code == 0 && report_mode) {
        report_print(store, t0, t1, stdout);
    }
    else if (exit_code == 0) {
        printf("readings above %.0f %%RH: %zu of %zu\n", RH_QUESTION,
               aux_count_above(aux, RH_QUESTION), aux_count(aux));
    }

    /* the output couldn't be written (a full disk, a write error): don't
       exit 0 as if it had been */
    if (fflush(stdout) == EOF || ferror(stdout)) {
        fprintf(stderr, "writing the output failed\n");
        exit_code = 1;
    }

    store_destroy(store);
    aux_destroy(aux);
    return exit_code;
}
