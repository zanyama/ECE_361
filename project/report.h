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

/*
report_print: prints the report to out, one line per record:
                  2026-10-06 08:00:46  PUMPING     25.0 C   50.0 %RH
              If t0 is after t1, or nothing falls in the window, prints
              one line that says so instead.

    Returns: how many records it printed; -1 if s or out is NULL
*/
int report_print(const store_t *s, time_t t0, time_t t1, FILE *out);

#endif
