/* copied from HW06 (SCENARIO_MAX_LINES is mine). The other limits are
   Claude's (12-04). */
#ifndef SCENARIO_H
#define SCENARIO_H

#include <stdint.h>
#include <time.h>

#define SCENARIO_MAX_LINES 1000
#define SCENARIO_MAX_TICK  1000000          /* about 11.5 days at 1 s a tick */
#define SCENARIO_MAX_START 253402300799LL   /* 9999-12-31 23:59:59 UTC */
#define SCENARIO_MIN_TEMP  (-50.0f)         /* the sensor's range (iom361) */
#define SCENARIO_MAX_TEMP  150.0f
#define SCENARIO_MAX_SWITCHES 0x7           /* CARD, TRIGGER, HANG_UP: bits 0..2 */

/*
scenario: loads a scenario file and finds the line in force at each tick
format: "start <timestamp>", then "tick temp rh switches" lines (switches in hex),
        # starts a comment
*/

/* one line of a scenario: when, the temp, %RH, and switch state */
typedef struct {
    int tick;
    float  temp_c;
    float  rh_pct;
    uint32_t switches;
} scenario_line_t;

/* a whole scenario: start time, how many lines were loaded, and the lines */
typedef struct {
    time_t start;
    int num_lines;
    scenario_line_t lines[SCENARIO_MAX_LINES];
} scenario_t;

/*
scenario_load: reads a scenario file into *scenario

    Takes:   file: the scenario file name
             scenario: where the loaded scenario is stored
    Returns: 0 on success
             -1 if the file can't be opened or reading it fails
             the number of the first bad line, counting every line from 1
             bad lines include: no start line, missing field(s), tick not
                                increasing, more than SCENARIO_MAX_LINES data
                                lines, first tick not 0, no data lines,
                                anything after the fields but a # comment,
                                a second start line, nan or inf, a data or
                                start line longer than 254 characters (a
                                longer comment or blank line is skipped), a
                                '\0' byte in any line, a tick below 0
                                or above SCENARIO_MAX_TICK, a start below 0
                                or above SCENARIO_MAX_START, a tick whose
                                time (start + tick) is past it, a field with
                                something stuck to it ("10.5", "25.050.0",
                                "0x"), a hex temp or rh ("0x19"), a number too big for its type, temp
                                outside -50..150, rh outside 0..100,
                                switches above 0x7 or with a sign
    Assumes: file and scenario are not NULL
*/
int scenario_load(const char *file, scenario_t *scenario);

/*
scenario_at: finds the line at a tick value (values hold between lines)

    Takes:   scenario: the loaded scenario
             tick: the second to look up
             from: where to start looking: the index this function returned
                   for the previous tick, or 0 for the first tick. Out of
                   range counts as 0.
    Returns: the index of the last line whose tick is <= tick
             (O(lines after from), so a run that passes the last answer back
             in costs O(ticks + lines) in total)
    Assumes: scenario was loaded properly (so num_lines >= 1
             and lines[0].tick == 0)
             tick >= 0. A "from" whose line is after tick is not used
             (it starts over at line 0), so any "from" gives the right
             answer; it is only fast when tick moves forward.
*/
int scenario_at(const scenario_t *scenario, int tick, int from);

#endif
