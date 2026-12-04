/* test_aux: the sorted dynamic array (written by Claude).
 * Covers the spec's list: search an empty array; grow past 4; search for the
 * first value, the last value, a value that is absent, one below all values,
 * and one above all values. Plus sorted order, duplicates, count_above, NULL. */
#include <stdio.h>
#include <math.h>     /* NAN, INFINITY */
#include "aux.h"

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

/* true if every value is >= the one before it */
static int is_sorted(const aux_t *a) {
    float prev, cur;
    for (size_t i = 1; i < aux_count(a); i++) {
        aux_get(a, i - 1, &prev);
        aux_get(a, i, &cur);
        if (cur < prev) {
            return 0;
        }
    }
    return 1;
}

/* NULL and empty arrays */
static void test_empty(void) {
    aux_t *a = aux_create();
    size_t idx = 99;
    float v = -1;

    check_int("create: not NULL",              a != NULL, 1);
    check_int("create: count 0",               (int)aux_count(a), 0);
    check_int("create: capacity AUX_START",    (int)aux_capacity(a), AUX_START);
    check_int("empty: find returns -1",        aux_find(a, 50.0f, &idx), -1);
    check_int("empty: find leaves index",      (int)idx, 99);
    check_int("empty: count_above is 0",       (int)aux_count_above(a, 70.0f), 0);
    check_int("empty: get returns -1",         aux_get(a, 0, &v), -1);

    check_int("NULL: add returns -1",          aux_add(NULL, 1.0f), -1);
    check_int("NULL: find returns -1",         aux_find(NULL, 1.0f, &idx), -1);
    check_int("NULL: count is 0",              (int)aux_count(NULL), 0);
    check_int("NULL: count_above is 0",        (int)aux_count_above(NULL, 0.0f), 0);
    aux_destroy(NULL);   /* must not crash */

    aux_destroy(a);
}

/* adding out of order keeps it sorted; growing past 4 doubles the room */
static void test_grow_and_sort(void) {
    aux_t *a = aux_create();
    float in[] = { 55.0f, 40.5f, 72.3f, 40.5f, 90.0f, 12.0f };
    int n = sizeof in / sizeof in[0];
    float v;

    for (int i = 0; i < 4; i++) {
        aux_add(a, in[i]);
    }
    check_int("4 adds: count 4",               (int)aux_count(a), 4);
    check_int("4 adds: capacity still 4",      (int)aux_capacity(a), 4);

    check_int("5th add returns 0",             aux_add(a, in[4]), 0);
    check_int("5th add: capacity doubles to 8", (int)aux_capacity(a), 8);
    aux_add(a, in[5]);
    check_int("6 adds: count 6",               (int)aux_count(a), n);
    check_int("6 adds: not sorted before aux_sort", is_sorted(a), 0);
    aux_sort(a);
    check_int("6 adds: sorted after aux_sort", is_sorted(a), 1);

    aux_get(a, 0, &v);
    check_int("smallest is first (12.0)",      v == 12.0f, 1);
    aux_get(a, 5, &v);
    check_int("largest is last (90.0)",        v == 90.0f, 1);
    check_int("get past the end returns -1",   aux_get(a, 6, &v), -1);

    aux_destroy(a);
}

/* binary search: first, last, absent, below all, above all */
static void test_find(void) {
    aux_t *a = aux_create();
    float in[] = { 30.0f, 45.2f, 50.0f, 61.7f, 70.0f, 70.1f, 88.8f };
    int n = sizeof in / sizeof in[0];
    size_t idx;
    float v;

    for (int i = n - 1; i >= 0; i--) {   /* backwards on purpose */
        aux_add(a, in[i]);
    }
    aux_sort(a);

    check_int("find first value",              aux_find(a, 30.0f, &idx), 0);
    check_int("find first value: index 0",     (int)idx, 0);
    check_int("find last value",               aux_find(a, 88.8f, &idx), 0);
    check_int("find last value: index 6",      (int)idx, n - 1);
    check_int("find middle value",             aux_find(a, 61.7f, &idx), 0);
    check_int("find middle value: index 3",    (int)idx, 3);

    idx = 99;
    check_int("find absent value",             aux_find(a, 55.5f, &idx), -1);
    check_int("find absent: index unchanged",  (int)idx, 99);
    check_int("find below all",                aux_find(a, 1.0f, &idx), -1);
    check_int("find above all",                aux_find(a, 99.9f, &idx), -1);
    check_int("find with NULL index",          aux_find(a, 50.0f, NULL), 0);

    /* duplicates: any one of them is fine, but it must hold that value */
    aux_add(a, 50.0f);
    aux_add(a, 50.0f);
    aux_sort(a);
    check_int("find a duplicate",              aux_find(a, 50.0f, &idx), 0);
    aux_get(a, idx, &v);
    check_int("duplicate index holds 50.0",    v == 50.0f, 1);
    check_int("still sorted after duplicates", is_sorted(a), 1);

    aux_destroy(a);
}

/* count_above: strictly greater, so a value equal to the threshold doesn't count */
static void test_count_above(void) {
    aux_t *a = aux_create();
    float in[] = { 65.0f, 70.0f, 70.0f, 70.1f, 75.0f, 99.0f };
    int n = sizeof in / sizeof in[0];

    for (int i = 0; i < n; i++) {
        aux_add(a, in[i]);
    }
    aux_sort(a);

    check_int("above 70: 3 (70.0 itself doesn't count)", (int)aux_count_above(a, 70.0f), 3);
    check_int("above below-all: all 6",        (int)aux_count_above(a, 10.0f), n);
    check_int("above above-all: 0",            (int)aux_count_above(a, 99.0f), 0);
    check_int("above 69.9: 5",                 (int)aux_count_above(a, 69.9f), 5);

    aux_destroy(a);
}

/* many adds: grows several times, stays sorted */
static void test_many(void) {
    aux_t *a = aux_create();
    for (int i = 0; i < 100; i++) {
        aux_add(a, (float)((i * 37) % 100));   /* 0..99 in a scrambled order */
    }
    check_int("100 adds: count 100",           (int)aux_count(a), 100);
    check_int("100 adds: capacity 128",        (int)aux_capacity(a), 128);
    aux_sort(a);
    check_int("100 adds: sorted",              is_sorted(a), 1);
    check_int("100 adds: above 69 is 30",      (int)aux_count_above(a, 69.0f), 30);
    aux_destroy(a);
}

/* aux_add only appends: values stay in the order they were added until aux_sort */
static void test_append_order(void) {
    aux_t *a = aux_create();
    float v;

    aux_add(a, 30.0f);
    aux_add(a, 10.0f);
    aux_add(a, 20.0f);

    aux_get(a, 0, &v);
    check_int("append: index 0 is the first added (30)",  v == 30.0f, 1);
    aux_get(a, 1, &v);
    check_int("append: index 1 is the second added (10)", v == 10.0f, 1);
    aux_get(a, 2, &v);
    check_int("append: index 2 is the third added (20)",  v == 20.0f, 1);

    aux_destroy(a);
}

/* aux_sort: scrambled input, every index holds its value, plus the edge cases */
static void test_sort(void) {
    aux_t *a = aux_create();
    float v;
    int all_right = 1;

    aux_sort(NULL);                                  /* must not crash */
    aux_sort(a);                                     /* empty: must not crash */
    check_int("sort empty: count stays 0",     (int)aux_count(a), 0);

    for (int i = 0; i < 100; i++) {
        aux_add(a, (float)((i * 37) % 100));         /* 0..99, scrambled */
    }
    aux_sort(a);
    for (int i = 0; i < 100; i++) {
        aux_get(a, (size_t)i, &v);
        if (v != (float)i) {
            all_right = 0;
        }
    }
    check_int("sort: index i holds value i (0..99)", all_right, 1);
    check_int("sort: count unchanged",         (int)aux_count(a), 100);

    aux_sort(a);                                     /* already sorted: stays sorted */
    check_int("sort twice: still sorted",      is_sorted(a), 1);

    aux_add(a, 5.0f);                                /* a late add, then sort again */
    aux_sort(a);
    check_int("add after sort, sort again: sorted", is_sorted(a), 1);
    check_int("add after sort: count 101",     (int)aux_count(a), 101);

    aux_destroy(a);
}

/* find and count_above sort by themselves when an add came after the last sort */
static void test_lazy_sort(void) {
    aux_t *a = aux_create();
    size_t idx;
    float v;

    aux_add(a, 80.0f);
    aux_add(a, 20.0f);
    aux_add(a, 50.0f);

    /* no aux_sort call: the queries must still be right */
    check_int("lazy: above 40 is 2",           (int)aux_count_above(a, 40.0f), 2);
    check_int("lazy: find 20 works",           aux_find(a, 20.0f, &idx), 0);
    check_int("lazy: 20 is at index 0",        (int)idx, 0);
    check_int("lazy: now sorted",              is_sorted(a), 1);

    /* a late add after the array was sorted: the flag must be cleared again */
    aux_add(a, 10.0f);
    check_int("lazy: find 10 after a late add", aux_find(a, 10.0f, &idx), 0);
    check_int("lazy: 10 is at index 0",        (int)idx, 0);
    aux_get(a, 0, &v);
    check_int("lazy: index 0 holds 10",        v == 10.0f, 1);

    aux_add(a, 90.0f);
    check_int("lazy: above 40 is 3 after another add", (int)aux_count_above(a, 40.0f), 3);

    aux_destroy(a);
}

/* nan and inf have no place in the order: refused, nothing added */
static void test_not_a_number(void) {
    aux_t *a = aux_create();
    check_int("nan refused",                   aux_add(a, NAN), -1);
    check_int("inf refused",                   aux_add(a, INFINITY), -1);
    check_int("refused: count 0",              (int)aux_count(a), 0);
    check_int("a real value still works",      aux_add(a, 50.0f), 0);
    aux_destroy(a);
}

int main(void) {
    test_empty();
    test_not_a_number();
    test_grow_and_sort();
    test_find();
    test_count_above();
    test_many();
    test_append_order();
    test_sort();
    test_lazy_sort();

    printf("\n%d of %d tests passed\n", total - failures, total);
    return failures ? 1 : 0;
}
