#ifndef REPORT_H
#define REPORT_H

/*
 * report: prints all readings between t0 and t1 (Unix timestamps, both ends
 * count), in tick order, with state, temperature and humidity.
 * Reads the store through store.h only. (Interface by Claude.)
 */

#include <stdio.h>      /* FILE */
#include <time.h>       /* time_t */
#include "store.h"

/* most records report_collect copies in one call, if the caller's array has
   this much room (report_print has no limit: it prints as it goes) */
#define REPORT_MAX 1024

/*
report_collect: copies the records with t0 <= timestamp <= t1 into out,
                oldest first, at most max of them

    Takes:   a store, the window, an array, and how many it holds
    Returns: how many records are in the window (0 if none), even if that is
             more than max: then only the first max were copied. So the
             return value can be larger than max: read only
             out[0 .. min(return, max) - 1].
             -1 if s or out is NULL, or t0 is after t1
*/
int report_collect(const store_t *s, time_t t0, time_t t1, record_t *out, int max);

/*
report_print: prints the report to out, one line per record:
                  2026-10-06 08:00:46  PUMPING     25.0 C   50.0 %RH
              If t0 is after t1, or nothing falls in the window, prints
              one line that says so instead.

    Returns: how many records it printed; -1 if s or out is NULL
*/
int report_print(const store_t *s, time_t t0, time_t t1, FILE *out);

#endif
