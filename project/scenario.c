/* copied from HW06. By Claude: the nan/inf check (11-30); on 12-04 the
 * checks for trailing junk, a second start, a line too long, a tick or start
 * out of range, and the "from" index in scenario_at */
#include "scenario.h"
#include <stdio.h>
#include <string.h>   /* strchr */
#include <ctype.h>    /* isxdigit */
#include <math.h>     /* isfinite */

// index of the line in effect, at this tick. The caller passes the answer
// it got for the previous tick (0 the first time), so each call only looks at
// the lines from there on: the whole run costs O(ticks + lines), not
// O(ticks * lines)
int scenario_at(const scenario_t *scenario, int tick, int from) {

    // line 0 is tick 0 (load checks it), so its always in effect.
    // "from" is only a head start if it is a real line at or before this
    // tick; otherwise start over at the top
    int answer = 0;
    if (from > 0 && from < scenario->num_lines && scenario->lines[from].tick <= tick) {
        answer = from;
    }

    // go through each line from there, if the tick is at or before the given tick, keep advancing
    for (int i = answer; i < scenario->num_lines; i ++) {
        if (scenario->lines[i].tick <= tick) {
            answer = i;
        }

        // ticks increase, so every later line is also too late
        else {
            break;
        }
    }
    return answer;
}


/* Read a text file and fill in *scenario with the start time and the
data lines. Return 0 if the file is good, −1 if it can't be opened, or the
number of the first bad line */

int scenario_load(const char *file, scenario_t *scenario) {

    // open the file to read, check if its NULL (can't open)
    FILE *reading = fopen(file, "r");
    if (reading == NULL) {
        return -1;
    }

    // create line buffer, initialize variables
    char buff[256];          // holds one line of text
    int line_num = 0;        // which file line we're on
    int have_start = 0;      // have we seen the "start" line yet?
    int result = 0;          // the first bad line
    scenario->num_lines = 0; // no data lines stored yet

    // read the file, one line at a time
    while (fgets(buff, sizeof buff, reading) != NULL) {
        line_num ++;
        char first;
        long long value;
        int used = 0;   // characters read so far, set by %n

        // no '\n' and not the end of the file: the line didn't fit in buff,
        // and the rest of it would be read as a new line. bad line, stop
        if (strchr(buff, '\n') == NULL && !feof(reading)) {
            result = line_num;
            break;
        }

        // blank: skip
        if (sscanf(buff, " %c", &first) != 1)
            continue;

        // comment: skip
        if (first == '#')
            continue;

        // start line: log its value and indicate that we've seen it
        if (sscanf(buff, " start %lld %n", &value, &used) == 1) {
            // a second start line is a bad line, not a quiet change of the start
            if (have_start) {
                result = line_num;
                break;
            }
            // anything after the number except a # comment ("17912736OO"
            // would load as 17912736), or a start outside 1970..9999: bad
            // line, stop
            if ((buff[used] != '\0' && buff[used] != '#') ||
                value < 0 || value > SCENARIO_MAX_START) {
                result = line_num;
                break;
            }
            scenario->start = value;
            have_start = 1;
        }

        // otherwise its a data line
        else {
            unsigned long long sw;  // read wide, then checked: %x overflows silently
            float temp, rh;
            long long tick;    // read wide, then checked: %d overflows silently
            int sw_end = 0;    // where the switches field ends, set by %n
            int n = sscanf(buff, "%lld %f %f %llx%n %n", &tick, &temp, &rh, &sw, &sw_end, &used);

            // not enough fields: bad line, stop
            if (n != 4) {
                result = line_num;
                break;
            }

            // switches: more than 32 bits, or "0x" with no digit after it
            // (it reads as 0): bad line, stop
            if (sw > 0xFFFFFFFFULL || !isxdigit((unsigned char) buff[sw_end - 1])) {
                result = line_num;
                break;
            }

            // anything after the 4 fields except a # comment: bad line, stop
            // ("0 25.0 50.0 0x0 junk" used to load without a word)
            if (buff[used] != '\0' && buff[used] != '#') {
                result = line_num;
                break;
            }

            // temp or rh is not a real number ("nan", "inf"): bad line, stop.
            // %f accepts them, and the sensor would read nan as -50.0 C (cool)
            if (!isfinite(temp) || !isfinite(rh)) {
                result = line_num;
                break;
            }

            // tick out of range (negative, or past SCENARIO_MAX_TICK, which
            // also catches a number too big for an int): bad line, stop
            if (tick < 0 || tick > SCENARIO_MAX_TICK) {
                result = line_num;
                break;
            }

            // haven't started yet: bad line, stop
            if (!have_start) {
                result = line_num;
                break;
            }

            // a tick whose time is past 9999-12-31 23:59:59: its date can't
            // be printed. bad line, stop
            if (scenario->start + tick > SCENARIO_MAX_START) {
                result = line_num;
                break;
            }

            // first data line must be tick 0: bad line, stop
            if (scenario->num_lines == 0 && tick != 0) {
                result = line_num;
                break;
            }

            // tick must be greater than the previous line's tick: bad line, stop
            if (scenario->num_lines > 0 && tick <= scenario->lines[scenario->num_lines - 1].tick) {
                result = line_num;
                break;
            }

            // num_lines is at or over the max: bad line, stop
            if (scenario->num_lines >= SCENARIO_MAX_LINES) {
                result = line_num;
                break;
            }

            // passed each check: fill the next free slot, then count it
            scenario_line_t *slot = &scenario->lines[scenario->num_lines];

            slot->tick = (int) tick;
            slot->temp_c = temp;
            slot->rh_pct = rh;
            slot->switches = (uint32_t) sw;
            scenario->num_lines ++;
        }
    }

    // fgets stopped because reading failed (a directory, a disk error), not
    // because the file ended: say the file couldn't be read, instead of
    // using half of it
    if (result == 0 && ferror(reading)) {
        result = -1;
    }

    // no error, but no data lines: bad, point to the line after the last
    if (result == 0 && scenario->num_lines == 0) {
        result = line_num + 1;
    }
    fclose(reading);
    return result;

}
