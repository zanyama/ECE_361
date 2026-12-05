/* copied from HW06 (the loop, the line checks, scenario_at). By Claude: the
 * nan/inf check (11-30); on 12-04 the field parsing with strtoll / strtof /
 * strtoull (read_ll, read_float, read_hex, rest_is_empty, which replace my
 * sscanf calls), read_line (replaces fgets: reads each line whole, flags
 * one too long or with a '\0' byte), the checks for trailing junk, a second
 * start, a line too long, values out of range, read errors, and the "from" index in
 * scenario_at */
#include "scenario.h"
#include <stdio.h>
#include <string.h>   /* strncmp */
#include <ctype.h>    /* isspace, isxdigit */
#include <stdlib.h>   /* strtoll, strtof, strtoull */
#include <errno.h>    /* errno, ERANGE */
#include <math.h>     /* isfinite, fabsf, HUGE_VALF */
#include <time.h>     /* time_t */

/* a start up to the year 9999 needs a 64-bit time_t; with 32 bits, anything
   after 2038 would be cut down without a word */
_Static_assert(sizeof(time_t) >= 8, "scenario_load needs a 64-bit time_t");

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


/* moves *p past any whitespace (the same set isspace and field_ends use) */
static void skip_space(const char **p) {
    while (isspace((unsigned char) **p)) {
        (*p)++;
    }
}

/* 1 if the character after a number ends the field: a space, the end of
   the line, the end of the text, or a # comment stuck to it ("0x1#note") */
static int field_ends(char c) {
    return c == '\0' || c == '#' || isspace((unsigned char) c);
}

/* reads a whole decimal number at *p into *out and moves *p past it.
   Returns 0 if there is none, it is too big (ERANGE), or something is
   stuck to it ("10.5", "12x") */
static int read_ll(const char **p, long long *out) {
    skip_space(p);
    char *end;
    errno = 0;
    long long v = strtoll(*p, &end, 10);
    if (end == *p || errno == ERANGE || !field_ends(*end)) {
        return 0;
    }
    *out = v;
    *p = end;
    return 1;
}

/* the same for a float ("25.0", "-3.5", also "nan" and "inf", which the
   caller checks). ERANGE is bad only on overflow: a tiny value like 1e-40
   also sets it, but it is still a real (near 0) number */
static int read_float(const char **p, float *out) {
    skip_space(p);
    char *end;
    errno = 0;
    // strtof also reads hex floats ("0x19" is 25.0): a switches value typed
    // in the temp column would load as a temperature. Only decimal here
    const char *q = *p;
    if (*q == '+' || *q == '-') {
        q++;
    }
    if (q[0] == '0' && (q[1] == 'x' || q[1] == 'X')) {
        return 0;
    }
    float v = strtof(*p, &end);
    int overflow = (errno == ERANGE && fabsf(v) == HUGE_VALF);
    if (end == *p || overflow || !field_ends(*end)) {
        return 0;
    }
    *out = v;
    *p = end;
    return 1;
}

/* the same for a hex number ("0x1", "2"); no sign allowed, and "0x" with no
   digit after it fails (strtoull reads the 0, then the x is stuck to it) */
static int read_hex(const char **p, unsigned long long *out) {
    skip_space(p);
    if (!isxdigit((unsigned char) **p)) {
        return 0;
    }
    char *end;
    errno = 0;
    unsigned long long v = strtoull(*p, &end, 16);
    if (end == *p || errno == ERANGE || !field_ends(*end)) {
        return 0;
    }
    *out = v;
    *p = end;
    return 1;
}

/* 1 if only spaces and maybe a # comment are left */
static int rest_is_empty(const char *p) {
    while (isspace((unsigned char) *p)) {
        p++;
    }
    return *p == '\0' || *p == '#';
}


/* reads one line, up to its '\n' or the end of the file, into buff (at
   most size - 1 characters, then a '\0'). It always reads the whole line,
   so the next call starts on the next one. *first is the line's first
   non-space character ('\0' if it has none), even if that is past what fit.
   *too_long is 1 if the line didn't fit; *has_nul is 1 if it holds a '\0'
   byte (the parsing would stop there and miss the rest).
   Returns 0 at the end of the file with nothing read, else 1 */
static int read_line(FILE *f, char *buff, size_t size, char *first,
                     int *too_long, int *has_nul) {
    size_t len = 0;
    int c;
    int any = 0;

    *first = '\0';
    *too_long = 0;
    *has_nul = 0;
    while ((c = fgetc(f)) != EOF) {
        any = 1;
        if (c == '\n') {
            break;
        }
        if (c == '\0') {
            *has_nul = 1;
        }
        if (*first == '\0' && !isspace(c)) {
            *first = (char) c;
        }
        if (len < size - 1) {
            buff[len++] = (char) c;
        }
        else {
            *too_long = 1;
        }
    }
    buff[len] = '\0';
    return any;
}


/* Read a text file and fill in *scenario with the start time and the
data lines. Return 0 if the file is good, −1 if it can't be opened or read, or the
number of the first bad line */

int scenario_load(const char *file, scenario_t *scenario) {

    // open the file to read, check if its NULL (can't open)
    FILE *reading = fopen(file, "r");
    if (reading == NULL) {
        return -1;
    }

    // create line buffer, initialize variables
    char buff[255];          // one line: up to 254 characters, then '\0'
    int line_num = 0;        // which file line we're on
    int have_start = 0;      // have we seen the "start" line yet?
    int result = 0;          // the first bad line
    scenario->num_lines = 0; // no data lines stored yet

    // read the file, one line at a time
    char first;              // the line's first non-space character
    int too_long, has_nul;
    while (read_line(reading, buff, sizeof buff, &first, &too_long, &has_nul)) {
        line_num ++;
        long long value;

        // a '\0' byte in the line: everything after it would be missed
        // (even in a comment, where it once hid the next line). bad line, stop
        if (has_nul) {
            result = line_num;
            break;
        }

        // blank or comment: skip, however long (read_line already read
        // the whole line, so nothing in its tail loads)
        if (first == '\0' || first == '#')
            continue;

        // a data or start line longer than 254 characters: bad line, stop
        if (too_long) {
            result = line_num;
            break;
        }

        // each field is read on its own with strtoll / strtof / strtoull,
        // which say where the number ended and report overflow (ERANGE).
        // (sscanf let one field run into the next, and overflow in it is
        // undefined.)
        const char *p = buff;
        skip_space(&p);

        // start line: log its value and indicate that we've seen it
        if (strncmp(p, "start", 5) == 0) {
            p += 5;
            // "start" then a space, a whole number, and nothing after it but
            // a # comment ("start1791273600", "start 17912736OO" are bad);
            // only one start line; and a start in 1970..9999: else bad line, stop
            if (!isspace((unsigned char) *p) || !read_ll(&p, &value) || !rest_is_empty(p) ||
                have_start || value < 0 || value > SCENARIO_MAX_START) {
                result = line_num;
                break;
            }
            scenario->start = value;
            have_start = 1;
        }

        // otherwise its a data line
        else {
            long long tick;
            float temp, rh;
            unsigned long long sw;

            // exactly 4 fields, each ending at a space, then nothing but a
            // # comment ("10.5 25 50", "0 25.050.0 0x1", "0 25 50 0x",
            // "0 25 50 0x0 junk" are all bad): else bad line, stop
            if (!read_ll(&p, &tick) || !read_float(&p, &temp) || !read_float(&p, &rh) ||
                !read_hex(&p, &sw) || !rest_is_empty(p)) {
                result = line_num;
                break;
            }

            // temp or rh is not a real number ("nan", "inf"): bad line, stop.
            // strtof accepts them, and the sensor would read nan as -50.0 C (cool)
            if (!isfinite(temp) || !isfinite(rh)) {
                result = line_num;
                break;
            }

            // values the hardware can't hold would be changed without a word
            // (iom361 clamps temp to -50..150 C and rh to 0..100 %RH, and
            // only switch bits 0..2 exist): bad line, stop
            if (temp < SCENARIO_MIN_TEMP || temp > SCENARIO_MAX_TEMP ||
                rh < 0.0f || rh > 100.0f || sw > SCENARIO_MAX_SWITCHES) {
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
            slot->switches = (uint32_t) sw;   // at most 0x7, checked above
            scenario->num_lines ++;
        }
    }

    // reading failed (a directory, a disk error), not just ended: say the
    // file couldn't be read, instead of using half of it. Even if a line
    // was already called bad: it may only look bad because the error cut
    // it short
    if (ferror(reading)) {
        result = -1;
    }

    // no error, but no data lines: bad, point to the line after the last
    if (result == 0 && scenario->num_lines == 0) {
        result = line_num + 1;
    }
    fclose(reading);
    return result;

}
