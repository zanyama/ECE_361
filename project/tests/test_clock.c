/* test_clock: clock_stamp and clock_format (written by Claude) */
#include <stdio.h>
#include <string.h>
#include "clock.h"

/* create ints to track total number of tests and number of failures */
static int total = 0;
static int failures = 0;

/* check_int() borrowed from other test file: compares got and want */
static void check_int(const char *name, int got, int want) {
    total++;
    if (got == want) {
        printf("PASS %s\n", name);
    }
    else {
        printf("FAIL %s: got %d, want %d\n", name, got, want);
        failures++;
    }
}

/* same as check_int, for strings: strcmp returns 0 when they match */
static void check_str(const char *name, const char *got, const char *want) {
    total++;
    if (strcmp(got, want) == 0) {
        printf("PASS %s\n", name);
    }
    else {
        printf("FAIL %s: got \"%s\", want \"%s\"\n", name, got, want);
        failures++;
    }
}

/* stamps start + tick, formats it, and checks both the return value and the text */
static void check_clock(const char *name, time_t start, long tick, const char *want) {
    char buf[CLOCK_BUF_SIZE];
    char label[64];

    int ok = clock_format(clock_stamp(start, tick), buf, sizeof buf);

    snprintf(label, sizeof label, "%s: returns 1", name);
    check_int(label, ok, 1);

    snprintf(label, sizeof label, "%s: text", name);
    check_str(label, buf, want);
}

int main(void) {
    /* the 4 clock tests from the assignment */
    check_clock("start prints as given", 1791273600, 0,  "2026-10-06 08:00:00");
    check_clock("59 s later",            1791273600, 59, "2026-10-06 08:00:59");
    check_clock("23:59:59 + 1 s",        1798761599, 1,  "2027-01-01 00:00:00");  /* 31 Dec 2026 23:59:59 */
    check_clock("28 Feb 2027 -> 1 Mar",  1803859199, 1,  "2027-03-01 00:00:00");  /* 2027 is not a leap year */

    /* clock_stamp alone: start + tick */
    check_int("stamp: start + 100", (int)(clock_stamp(1791273600, 100) - 1791273600), 100);

    /* clock_format must refuse a bad buffer */
    char small[5];
    check_int("format: buffer too small", clock_format(1791273600, small, sizeof small), 0);
    check_int("format: NULL buffer",      clock_format(1791273600, NULL, CLOCK_BUF_SIZE), 0);

    printf("\n%d of %d tests passed\n", total - failures, total);
    return failures ? 1 : 0;
}
