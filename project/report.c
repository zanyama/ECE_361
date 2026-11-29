/* report.c: the time-window report. Reads the store only through store.h:
 * store_walk hands us every record, we keep the ones in the window, then
 * sort what we kept by timestamp.
 *
 * Skeleton by Claude (the ctx struct, the signatures, the TODO steps);
 * the bodies are yours. Delete the (void) lines and placeholder returns. */

#include "report.h"
#include "clock.h"      /* clock_format, CLOCK_BUF_SIZE */
#include "fsm.h"        /* fsm_state_name */

/* what store_walk passes through to keep_if_in_window */
typedef struct {
    time_t   t0, t1;    /* the window */
    record_t *out;      /* where kept records go */
    int      max;       /* room in out */
    int      n;         /* how many kept so far */
} window_t;

/* visit function for store_walk: copies r into the window's array if its
 * timestamp is inside [t0, t1] and there's still room */
static void keep_if_in_window(const record_t *r, void *ctx) {
    window_t *w = ctx;
    time_t t = r->reading.timestamp;
    if ((w->t0 <= t) && (t <= w->t1) && (w->n < w->max)) {
        w->out[w->n] = *r;
        w->n++;
    }
}

/* insertion sort by timestamp, smallest first (n is small; same shifting
 * idea as aux_add) */
static void sort_by_time(record_t *a, int n) {
    for (int i = 1; i < n; i++) {
        record_t key = a[i];
        int j = i - 1;
        while (j >= 0 && a[j].reading.timestamp > key.reading.timestamp) {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = key;
    }
}

int report_collect(const store_t *s, time_t t0, time_t t1, record_t *out, int max) {
    if ((s == NULL || out == NULL) || ( t0 > t1)) {
        return -1;
    }

    window_t w = { t0, t1, out, max, 0 };
    store_walk(s, keep_if_in_window, &w);
    sort_by_time(out, w.n);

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
