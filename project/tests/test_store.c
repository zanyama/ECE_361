#include <stdio.h>
#include "store.h"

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

/* a record with only the humidity set */
static record_t make(float rh) {
    record_t r = { { 0, 25.0f, rh }, STATE_IDLE, 0 };
    return r;
}

/* ---- find / walk / height tests (written by Claude) ---- */

/* ctx for the visit functions: the keys seen, in the order they came */
typedef struct {
    int keys[200];
    int n;
} seen_t;

/* visit function: writes down each record's key */
static void remember(const record_t *r, void *ctx) {
    seen_t *seen = ctx;
    if (seen->n < 200) {
        seen->keys[seen->n] = record_key(r);
    }
    seen->n++;
}

static void test_key(void) {
    record_t r = make(45.2f);
    check_int("key: 45.2 is 45", record_key(&r), 45);
    r = make(45.9f);
    check_int("key: 45.9 is 45", record_key(&r), 45);
    r = make(46.0f);
    check_int("key: 46.0 is 46", record_key(&r), 46);
}

static void test_find(void) {
    store_t *s = store_create();
    float in[] = { 70.0f, 50.0f, 50.4f, 30.0f, 50.9f, 90.0f, 50.1f };
    int n = sizeof in / sizeof in[0];
    for (int i = 0; i < n; i++) {
        record_t r = make(in[i]);
        store_insert(s, &r);
    }

    seen_t seen = { {0}, 0 };
    check_int("find: 4 duplicates of key 50", store_find(s, 50, remember, &seen), 4);
    check_int("find: visited all 4",          seen.n, 4);
    int all50 = 1;
    for (int i = 0; i < seen.n; i++) {
        if (seen.keys[i] != 50) all50 = 0;
    }
    check_int("find: every one has key 50",   all50, 1);

    check_int("find: a single key (30)",      store_find(s, 30, NULL, NULL), 1);
    seen.n = 0;
    check_int("find: absent key returns 0",   store_find(s, 55, remember, &seen), 0);
    check_int("find: absent key visits none", seen.n, 0);
    check_int("find: NULL store",             store_find(NULL, 50, NULL, NULL), 0);

    store_destroy(s);
}

static void test_walk(void) {
    store_t *s = store_create();
    seen_t seen = { {0}, 0 };

    store_walk(s, remember, &seen);
    check_int("walk: empty visits none",      seen.n, 0);

    for (int i = 0; i < 100; i++) {
        record_t r = make((float)((i * 37) % 100));   /* scrambled 0..99 */
        store_insert(s, &r);
    }
    store_walk(s, remember, &seen);
    check_int("walk: visits all 100",         seen.n, 100);
    int in_order = 1;
    for (int i = 1; i < seen.n; i++) {
        if (seen.keys[i] < seen.keys[i - 1]) in_order = 0;
    }
    check_int("walk: in key order",           in_order, 1);

    store_walk(NULL, remember, &seen);   /* must not crash */
    store_walk(s, NULL, NULL);           /* must not crash */
    store_destroy(s);
}

/* 0, 1 and 2 records are the same for the array and for any tree.
 * The 100-insert height test comes with the tree. */
static void test_height(void) {
    store_t *s = store_create();
    check_int("height: empty is 0",           store_height(s), 0);
    record_t r = make(50.0f);
    store_insert(s, &r);
    check_int("height: 1 record is 1",        store_height(s), 1);
    r = make(60.0f);
    store_insert(s, &r);
    check_int("height: 2 records is 2",       store_height(s), 2);
    check_int("height: NULL is 0",            store_height(NULL), 0);
    store_destroy(s);
}

int main(void) {
    /* record_compare */
    record_t a = make(45.2f), b = make(45.7f);
    check_int("compare: same 1% step", record_compare(&a, &b), 0);

    a = make(45.7f); b = make(46.2f);
    check_int("compare: neighboring steps", record_compare(&a, &b) < 0, 1);

    a = make(45.9f); b = make(46.0f);
    check_int("compare: on a step boundary", record_compare(&a, &b) < 0, 1);

    /* insert and count */
    store_t *s = store_create();
    check_int("create", s != NULL, 1);
    check_int("empty: count", store_count(s), 0);

    a = make(50.0f);
    check_int("insert", store_insert(s, &a), 0);
    check_int("1 insert: count", store_count(s), 1);

    for (int i = 0; i < 99; i++) {
        a = make(99.0f - i);
        store_insert(s, &a);
    }
    check_int("100 inserts: count", store_count(s), 100);

    /* NULL arguments */
    check_int("insert NULL store", store_insert(NULL, &a), -1);
    check_int("insert NULL record", store_insert(s, NULL), -1);
    check_int("count NULL", store_count(NULL), 0);

    store_destroy(s);
    store_destroy(NULL);

    test_key();
    test_find();
    test_walk();
    test_height();

    printf("\n%d of %d tests passed\n", total - failures, total);
    return failures ? 1 : 0;
}
