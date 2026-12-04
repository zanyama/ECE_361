/* copied from HW06; the nan/inf check is by Claude (11-30) */
#include "scenario.h"
#include <stdio.h>
#include <math.h>     /* isfinite */

// index of the line in effect, at this tick. The caller passes the answer
// it got for the previous tick (0 the first time), so each call only looks at
// the lines from there on: the whole run costs O(ticks + lines), not
// O(ticks * lines)
int scenario_at(const scenario_t *scenario, int tick, int from) {

    // line 0 is tick 0 (load checks it), so its always in effect;
    // a bad "from" starts over at the top
    int answer = 0;
    if (from > 0 && from < scenario->num_lines) {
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

        // blank: skip
        if (sscanf(buff, " %c", &first) != 1)
            continue;

        // comment: skip
        if (first == '#')
            continue;

        // start line: log its value and indicate that we've seen it
        if (sscanf(buff, " start %lld", &value) == 1) {
            // a second start line is a bad line, not a quiet change of the start
            if (have_start) {
                result = line_num;
                break;
            }
            scenario->start = value;
            have_start = 1;
        }

        // otherwise its a data line
        else {
            unsigned int sw;
            float temp, rh;
            int tick;
            int used = 0;   // characters read so far, set by %n
            int n = sscanf(buff, "%d %f %f %x %n", &tick, &temp, &rh, &sw, &used);

            // not enough fields: bad line, stop
            if (n != 4) {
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

            // haven't started yet: bad line, stop
            if (!have_start) {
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

            slot->tick = tick;
            slot->temp_c = temp;
            slot->rh_pct = rh;
            slot->switches = sw;
            scenario->num_lines ++;
        }
    }

    // no error, but no data lines: bad, point to the line after the last
    if (result == 0 && scenario->num_lines == 0) {
        result = line_num + 1;
    }
    fclose(reading);
    return result;

}
