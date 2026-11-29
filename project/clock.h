/* clock: the device's time. A timestamp is a time_t (seconds since
   1 Jan 1970 UTC): the scenario's start time plus the tick, 1 s per tick.
   All times are UTC, so a trace prints the same on every computer. */
#ifndef CLOCK_H
#define CLOCK_H

#include <time.h>   // time_t, gmtime, strftime
#include <stddef.h> // size_t

/* "YYYY-MM-DD HH:MM:SS" is 19 characters, plus 1 for the '\0' */
#define CLOCK_BUF_SIZE 20

/* timestamp of a tick: start + tick seconds */
time_t clock_stamp(time_t start, long tick);

/* writes t as "YYYY-MM-DD HH:MM:SS" (UTC) into buf, which holds n chars.
   Returns 1 on success, 0 if buf is NULL, n is too small, or t can't be converted. */
int clock_format(time_t t, char *buf, size_t n);

#endif
