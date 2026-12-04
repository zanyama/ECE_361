/* report.c: the time-window report. Reads the store only through store.h:
 * store_between hands us the records in the window, already in time order,
 * so there is nothing to sort.
 *
 * Skeleton by Claude (the ctx struct, the signatures, the steps); the
 * bodies are mine. The first design (walk every record, keep the ones in
 * the window, insertion-sort them) was Claude's; the version below uses
 * store_between and is mine. */

#include "report.h"
#include "clock.h"      /* clock_format, CLOCK_BUF_SIZE */
#include "fsm.h"        /* fsm_state_name */

/* what store_between passes through to keep */
typedef struct {
    time_t   t0, t1;    /* the window */
    record_t *out;      /* where kept records go */
    int      max;       /* room in out */
    int      n;         /* how many kept so far */
} window_t;

/* copies r into the window's array if there is still room */
static void keep(const record_t *r, void *ctx) {
    window_t *w = ctx;
    if (w->n < w->max) {
        w->out[w->n] = *r;
        w->n++;
    }
}

int report_collect(const store_t *s, time_t t0, time_t t1, record_t *out, int max) {
    if ((s == NULL || out == NULL) || (t0 > t1)) {
        return -1;
    }

    window_t w = { t0, t1, out, max, 0 };
    store_between(s, t0, t1, keep, &w);   /* already in time order: no sort */

    return w.n;
}

int report_print(const store_t *s, time_t t0, time_t t1, FILE *out) {
    if (s == NULL || out == NULL) {
        return -1;
    }

    if (t0 > t1) {
        fprintf(out, "report: t0 is after t1, nothing to report\n");

        return 0;
    }

    static record_t recs[REPORT_MAX]; //(static: 24 KB is big for the stack)
    int n = report_collect(s, t0, t1, recs, REPORT_MAX);

    if (n == 0) {
        fprintf(out, "report: no readings in the window\n");
        return 0;
    }

    for (int i = 0; i < n; i ++) {
        char when[CLOCK_BUF_SIZE];
        clock_format(recs[i].reading.timestamp, when, sizeof when);
        fprintf(out, "%s  %-10s  %5.1f C  %5.1f %%RH\n", when,
        fsm_state_name(recs[i].state),
        recs[i].reading.temp_c, recs[i].reading.rh_pct);
    }

    return n;
}
