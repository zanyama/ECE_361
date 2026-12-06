/* test_report: the time-window report (written by Claude).
 * Covers the spec's list: an empty window; t0 after t1; a reading exactly at
 * t0 and one exactly at t1; a window before the first reading. Plus tick
 * order (the store keeps humidity order) and the printed output. */
#include <stdio.h>
#include <string.h>
#include "report.h"

static int total = 0;
static int failures = 0;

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

#define T0 1791273600   /* 2026-10-06 08:00:00 UTC */

/* a record at T0 + tick with this humidity */
static record_t rec(int tick, float rh, fsm_state_t st) {
    record_t r = { { T0 + tick, 25.0f, rh }, st, 0 };
    return r;
}

/* ticks 0..9; humidity goes DOWN as time goes up, so the store's humidity
 * order is the reverse of tick order */
static store_t *ten_readings(void) {
    store_t *s = store_create();
    for (int t = 0; t < 10; t++) {
        record_t r = rec(t, 90.0f - 5 * t, t < 5 ? STATE_IDLE : STATE_PUMPING);
        store_insert(s, &r);
    }
    return s;
}

/* runs report_print into a temp file and reads it back */
static int print_to_string(const store_t *s, time_t t0, time_t t1, char *buf, size_t n) {
    FILE *f = tmpfile();
    if (f == NULL) {
        return -2;
    }
    int got = report_print(s, t0, t1, f);
    rewind(f);
    size_t len = fread(buf, 1, n - 1, f);
    buf[len] = '\0';
    fclose(f);
    return got;
}

/* the window edges, both ends counting, tick order, and empty windows,
 * all through report_print's output */
static void test_window(void) {
    store_t *s = ten_readings();
    char buf[4096];

    check_int("window 2..6: 5 readings",             print_to_string(s, T0 + 2, T0 + 6, buf, sizeof buf), 5);
    check_int("window 2..6: first is exactly t0",     strncmp(buf, "2026-10-06 08:00:02", 19), 0);
    check_int("window 2..6: has exactly t1",          strstr(buf, "08:00:06") != NULL, 1);
    check_int("window 2..6: nothing before t0",       strstr(buf, "08:00:01") == NULL, 1);
    check_int("window 2..6: nothing after t1",        strstr(buf, "08:00:07") == NULL, 1);
    /* the store keeps humidity order (the reverse here): the report must
       still come out in tick order */
    const char *p2 = strstr(buf, "08:00:02"), *p4 = strstr(buf, "08:00:04"), *p6 = strstr(buf, "08:00:06");
    check_int("window 2..6: in tick order",           p2 != NULL && p4 != NULL && p6 != NULL && p2 < p4 && p4 < p6, 1);

    check_int("t0 == t1: exactly one",                print_to_string(s, T0 + 3, T0 + 3, buf, sizeof buf), 1);
    check_int("whole run: all 10",                    print_to_string(s, T0, T0 + 9, buf, sizeof buf), 10);
    check_int("window before the first reading: 0",   print_to_string(s, T0 - 100, T0 - 1, buf, sizeof buf), 0);
    check_int("window after the last reading: 0",     print_to_string(s, T0 + 10, T0 + 50, buf, sizeof buf), 0);
    check_int("NULL out: -1",                         report_print(s, T0, T0 + 9, NULL), -1);
    store_destroy(s);

    store_t *empty = store_create();
    check_int("empty store: 0",                       print_to_string(empty, T0, T0 + 9, buf, sizeof buf), 0);
    check_int("empty store: says so",                 strstr(buf, "no readings") != NULL, 1);
    store_destroy(empty);
}

static void test_print(void) {
    store_t *s = ten_readings();
    char buf[4096];

    check_int("print 5..6: returns 2",                print_to_string(s, T0 + 5, T0 + 6, buf, sizeof buf), 2);
    check_int("print 5..6: first line",               strncmp(buf, "2026-10-06 08:00:05  PUMPING", 28), 0);
    check_int("print 5..6: has humidity 65.0",        strstr(buf, "65.0 %RH") != NULL, 1);

    check_int("print empty window: returns 0",        print_to_string(s, T0 + 20, T0 + 30, buf, sizeof buf), 0);
    check_int("print empty window: says so",          strstr(buf, "no readings") != NULL, 1);
    check_int("print t0 after t1: returns 0",         print_to_string(s, T0 + 6, T0 + 2, buf, sizeof buf), 0);
    check_int("print t0 after t1: says so",           strstr(buf, "after") != NULL, 1);
    check_int("print NULL store: -1",                 report_print(NULL, T0, T0, stdout), -1);

    store_destroy(s);
}

/* the store grows past its starting size, and report_print has no limit either */
static void test_print_big(void) {
    store_t *s = store_create();
    if (s == NULL) {
        check_int("print 3000: store_create worked", 0, 1);
        return;
    }
    for (int i = 0; i < 3000; i++) {
        record_t r = rec(i, (float)(i % 100), STATE_IDLE);
        store_insert(s, &r);
    }

    FILE *f = tmpfile();
    if (f == NULL) {
        check_int("print 3000: tmpfile worked", 0, 1);
        store_destroy(s);
        return;
    }
    int got = report_print(s, T0, T0 + 2999, f);
    check_int("print 3000 readings: returns 3000",    got, 3000);

    /* count the lines that were written */
    rewind(f);
    int lines = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (c == '\n') {
            lines++;
        }
    }
    check_int("print 3000 readings: 3000 lines",      lines, 3000);
    fclose(f);
    store_destroy(s);
}

int main(void) {
    test_window();
    test_print();
    test_print_big();

    printf("\n%d of %d tests passed\n", total - failures, total);
    return failures ? 1 : 0;
}
