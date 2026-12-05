#include <stdio.h>
#include <math.h>     /* NAN */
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

/* ctx for remember_stamp: the timestamps seen, in the order they came */
typedef struct {
    long t[200];
    int n;
} stamps_t;

/* visit function: writes down each record's timestamp */
static void remember_stamp(const record_t *r, void *ctx) {
    stamps_t *got = ctx;
    if (got->n < 200) {
        got->t[got->n] = (long) r->reading.timestamp;
    }
    got->n++;
}

/* inserts keys lo..hi middle first, then each half the same way,
 * which builds the shortest tree those keys can make */
static void insert_middle_first(store_t *s, int lo, int hi) {
    if (lo > hi) {
        return;
    }
    int mid = (lo + hi) / 2;
    record_t r = make((float) mid);
    store_insert(s, &r);
    insert_middle_first(s, lo, mid - 1);
    insert_middle_first(s, mid + 1, hi);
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

/* 0, 1 and 2 records are the same for any tree; 7 and 100 tell a real
 * height apart from the count */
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

    /* 7 keys inserted middle-first make a full tree: 3 levels */
    s = store_create();
    float full[] = { 50.0f, 30.0f, 70.0f, 20.0f, 40.0f, 60.0f, 80.0f };
    for (int i = 0; i < 7; i++) {
        r = make(full[i]);
        store_insert(s, &r);
    }
    check_int("height: 7 middle-first is 3",  store_height(s), 3);
    store_destroy(s);

    /* 100 rising keys: each goes right of the last, one long chain */
    s = store_create();
    for (int i = 0; i < 100; i++) {
        r = make((float) i);
        store_insert(s, &r);
    }
    check_int("height: 100 rising is 100",    store_height(s), 100);
    store_destroy(s);

    /* 100 keys, middle-first: as short as 100 nodes can be, 7 levels */
    s = store_create();
    insert_middle_first(s, 0, 99);
    check_int("height: 100 middle-first is 7", store_height(s), 7);
    check_int("height: 100 middle-first count", store_count(s), 100);
    store_destroy(s);
}

/* ctx for the growth test: how many records, and are the keys in order */
typedef struct {
    int n;
    int prev_key;
    int in_order;
} order_t;

/* visit function: counts the record and checks its key is not smaller than the last */
static void check_order(const record_t *r, void *ctx) {
    order_t *o = ctx;
    int k = record_key(r);
    if (k < o->prev_key) {
        o->in_order = 0;
    }
    o->prev_key = k;
    o->n++;
}

/* visit function: counts the records */
static void count_only(const record_t *r, void *ctx) {
    (void)r;
    (*(int *)ctx)++;
}

/* ctx for reinsert_once: the store, and whether it has inserted yet */
typedef struct {
    store_t *s;
    int done;
    int rc;
} reinsert_t;

/* visit function: inserts the record it is given back into the same store,
   once. r points into the store's own entries[] */
static void reinsert_once(const record_t *r, void *ctx) {
    reinsert_t *ri = ctx;
    if (!ri->done) {
        ri->done = 1;
        ri->rc = store_insert(ri->s, r);
    }
}

/* the store grows (starts with room for 64, doubles): the links are indexes,
 * so they must still be right after the arrays move. 5000 records with 100
 * keys in a scrambled order, so the arrays are reallocated 7 times with
 * the tree and its lists already built */
static void test_growth(void) {
    store_t *s = store_create();
    int ok = 1;
    int counts[100] = { 0 };

    for (int i = 0; i < 5000; i++) {
        int k = (i * 37) % 100;                 /* scrambled keys 0..99 */
        record_t r = make((float)k + 0.5f);
        r.reading.timestamp = i;                /* time order, as main does */
        if (store_insert(s, &r) != 0) {
            ok = 0;
        }
        counts[k]++;
    }
    check_int("grow: 5000 inserts all worked",      ok, 1);
    check_int("grow: count is 5000",                store_count(s), 5000);

    int all_keys = 1;
    for (int k = 0; k < 100; k++) {
        if (store_find(s, k, NULL, NULL) != counts[k]) {
            all_keys = 0;
        }
    }
    check_int("grow: every key still has all its records", all_keys, 1);

    order_t o = { 0, -1, 1 };
    store_walk(s, check_order, &o);
    check_int("grow: walk visits all 5000",         o.n, 5000);
    check_int("grow: walk is in key order",         o.in_order, 1);

    /* store_between still reads entries[] by time after the moves */
    int in_window = 0;
    store_between(s, 1000, 1999, count_only, &in_window);
    check_int("grow: between 1000..1999 is 1000",   in_window, 1000);

    /* an older timestamp is still refused after growing */
    record_t late = make(50.0f);
    late.reading.timestamp = 10;
    check_int("grow: older timestamp refused",      store_insert(s, &late), -1);
    check_int("grow: count stays 5000",             store_count(s), 5000);
    store_destroy(s);

    /* a destroyed store has no arrays: insert must refuse it, not write
       into freed memory, and destroying it twice must not free twice */
    s = store_create();
    record_t r = make(50.0f);
    store_insert(s, &r);
    store_destroy(s);
    check_int("destroyed: insert refused",          store_insert(s, &r), -1);
    check_int("destroyed: count 0",                 store_count(s), 0);
    store_destroy(s);                               /* must not crash */

    /* a humidity that is not a real number has no key: refused */
    s = store_create();
    r = make(NAN);
    check_int("nan humidity refused",               store_insert(s, &r), -1);
    r = make(1e10f);
    check_int("huge humidity refused",              store_insert(s, &r), -1);
    r = make(100.1f);
    check_int("humidity above 100 refused",         store_insert(s, &r), -1);
    r = make(-0.1f);
    check_int("humidity below 0 refused",           store_insert(s, &r), -1);
    check_int("refused ones not stored",            store_count(s), 0);
    r = make(100.0f);
    check_int("humidity 100.0 accepted",            store_insert(s, &r), 0);
    r = make(0.0f);
    check_int("humidity 0.0 accepted",              store_insert(s, &r), 0);
    store_destroy(s);
    s = store_create();

    /* inserting a record that lives in the store itself, at the moment the
       store has to grow (64 -> 128): store_insert must copy it before the
       realloc frees the old block (make asan catches it if not) */
    r = make(50.0f);
    for (int i = 0; i < 64; i++) {
        store_insert(s, &r);
    }
    reinsert_t ri = { s, 0, -1 };
    store_find(s, 50, reinsert_once, &ri);
    check_int("reinsert while growing works",       ri.rc, 0);
    check_int("reinsert: count 65",                 store_count(s), 65);
    store_destroy(s);
}

/* one node per key (12-01, written by Claude): steady humidity no longer
 * makes a long branch; the store has no fixed size (12-04) */
static void test_one_node_per_key(void) {
    store_t *s = store_create();
    record_t r = make(63.4f);
    for (int i = 0; i < 1024; i++) {
        r.reading.timestamp = i;
        store_insert(s, &r);
    }
    check_int("per key: 1024 same key, height 1",  store_height(s), 1);
    check_int("per key: 1024 same key, count",     store_count(s), 1024);
    check_int("per key: find gives all 1024",      store_find(s, 63, NULL, NULL), 1024);
    check_int("per key: 1025th insert now works",  store_insert(s, &r), 0);
    check_int("per key: count is 1025",            store_count(s), 1025);
    store_destroy(s);

    /* 3 keys, 30 records each, interleaved: 3 nodes, middle key first */
    s = store_create();
    float keys[] = { 50.0f, 40.0f, 60.0f };
    for (int i = 0; i < 90; i++) {
        r = make(keys[i % 3] + 0.5f);
        r.reading.timestamp = i;
        store_insert(s, &r);
    }
    check_int("per key: 3 keys x 30, height 2",    store_height(s), 2);
    check_int("per key: find 40 gives 30",         store_find(s, 40, NULL, NULL), 30);

    /* each key's records come back oldest first, in find and in walk */
    stamps_t got = { {0}, 0 };
    store_find(s, 40, remember_stamp, &got);
    int ok = got.n == 30;
    for (int i = 0; i < got.n; i++) if (got.t[i] != 1 + 3 * i) ok = 0;
    check_int("per key: find 40 in insert order",  ok, 1);
    got.n = 0;
    store_walk(s, remember_stamp, &got);
    ok = got.n == 90;   /* 40s: 1,4,..  then 50s: 0,3,..  then 60s: 2,5,.. */
    for (int i = 0; i < 30 && ok; i++) {
        if (got.t[i] != 1 + 3 * i || got.t[30 + i] != 3 * i || got.t[60 + i] != 2 + 3 * i) ok = 0;
    }
    check_int("per key: walk in key, then insert order", ok, 1);
    check_int("per key: find 45 gives 0",          store_find(s, 45, NULL, NULL), 0);
    store_destroy(s);
}

/* duplicates: find and walk hand back same-key records in insert order.
 * The timestamp records the order they went in. */
static void test_dup_order(void) {
    store_t *s = store_create();
    float in[] = { 50.2f, 30.0f, 50.8f, 70.0f, 50.0f, 50.5f };
    int n = sizeof in / sizeof in[0];
    for (int i = 0; i < n; i++) {
        record_t r = make(in[i]);
        r.reading.timestamp = i;
        store_insert(s, &r);
    }

    stamps_t got = { {0}, 0 };
    store_find(s, 50, remember_stamp, &got);
    int ok = got.n == 4 && got.t[0] == 0 && got.t[1] == 2
                        && got.t[2] == 4 && got.t[3] == 5;
    check_int("dups: find gives insert order", ok, 1);

    got.n = 0;
    store_walk(s, remember_stamp, &got);
    /* key order 30, 50 x4, 70; the 50s by insert order */
    ok = got.n == 6 && got.t[0] == 1 && got.t[1] == 0 && got.t[2] == 2
                    && got.t[3] == 4 && got.t[4] == 5 && got.t[5] == 3;
    check_int("dups: walk gives insert order", ok, 1);
    store_destroy(s);
}

/* store_between: the records in [t0, t1], in time order. Humidity is scrambled so the
 * tree's key order is NOT the time order: a pass means it reads by time. */
#define B0 1000   /* timestamp of the first reading */

static store_t *ten_scrambled(void) {
    store_t *s = store_create();
    float rh[] = { 80.0f, 20.0f, 60.0f, 40.0f, 90.0f, 10.0f, 70.0f, 30.0f, 50.0f, 55.0f };
    for (int i = 0; i < 10; i++) {
        record_t r = make(rh[i]);
        r.reading.timestamp = B0 + i;
        store_insert(s, &r);
    }
    return s;
}

/* true if got holds exactly the ticks first..last, in order */
static int ticks_are(const stamps_t *got, int first, int last) {
    if (got->n != last - first + 1) {
        return 0;
    }
    for (int i = 0; i < got->n; i++) {
        if (got->t[i] != B0 + first + i) {
            return 0;
        }
    }
    return 1;
}

static void test_between(void) {
    store_t *e = store_create();
    stamps_t got = { {0}, 0 };

    store_between(e, B0, B0 + 100, remember_stamp, &got);
    check_int("between: empty store visits nothing", got.n, 0);
    store_destroy(e);

    store_t *s = ten_scrambled();

    got.n = 0;
    store_between(s, B0 + 2, B0 + 6, remember_stamp, &got);
    check_int("between: 2..6 gives ticks 2,3,4,5,6 in order", ticks_are(&got, 2, 6), 1);

    got.n = 0;
    store_between(s, B0 - 50, B0 - 1, remember_stamp, &got);
    check_int("between: window before all data: 0", got.n, 0);

    got.n = 0;
    store_between(s, B0 + 10, B0 + 50, remember_stamp, &got);
    check_int("between: window after all data: 0", got.n, 0);

    got.n = 0;
    store_between(s, B0 + 4, B0 + 4, remember_stamp, &got);
    check_int("between: t0 == t1 on a tick gives that one record", ticks_are(&got, 4, 4), 1);

    got.n = 0;
    store_between(s, B0 + 4, B0 + 4 - 1, remember_stamp, &got);
    check_int("between: t0 after t1 visits nothing", got.n, 0);

    got.n = 0;
    store_between(s, B0 - 100, B0 + 100, remember_stamp, &got);
    check_int("between: the whole range gives all 10 in order", ticks_are(&got, 0, 9), 1);

    got.n = 0;
    store_between(s, B0, B0 + 9, remember_stamp, &got);
    check_int("between: both ends included (first and last tick)", ticks_are(&got, 0, 9), 1);

    got.n = 0;
    store_between(s, B0, B0, remember_stamp, &got);
    check_int("between: window of just the first tick", ticks_are(&got, 0, 0), 1);

    got.n = 0;
    store_between(s, B0 + 9, B0 + 9, remember_stamp, &got);
    check_int("between: window of just the last tick", ticks_are(&got, 9, 9), 1);

    got.n = 0;
    store_between(NULL, B0, B0 + 9, remember_stamp, &got);
    check_int("between: NULL store visits nothing", got.n, 0);
    store_between(s, B0, B0 + 9, NULL, &got);
    check_int("between: NULL visit does nothing", got.n, 0);

    store_destroy(s);
}

/* ctx for insert_every: the store, how many it visited, how many it added */
typedef struct {
    store_t *s;
    int visited;
    int added;
} every_t;

/* visit function: inserts a copy of every record it is given. The cap of
   1000 only stops the test if the store ever visits what was just added */
static void insert_every(const record_t *r, void *ctx) {
    every_t *ev = ctx;
    ev->visited++;
    if (ev->added < 1000 && store_insert(ev->s, r) == 0) {
        ev->added++;
    }
}

/* a visit that inserts must not see its own inserts: store_find and
   store_between visit only the records there were when they started.
   All timestamps are 0, so the copies are never older than the last record */
static void test_visit_inserts(void) {
    store_t *s = store_create();
    /* 40, so the inserts made during the visits pass 64 and then 128:
       entries[] moves while visit_list and store_between are using it */
    for (int i = 0; i < 40; i++) {
        record_t r = make(50.0f);       /* one key, a list of 40 */
        store_insert(s, &r);
    }

    every_t ev = { s, 0, 0 };
    int n = store_find(s, 50, insert_every, &ev);
    check_int("find + insert: returns the 40 that were there", n, 40);
    check_int("find + insert: visits 40",                      ev.visited, 40);
    check_int("find + insert: the 40 copies went in",          store_count(s), 80);

    every_t ev2 = { s, 0, 0 };
    store_between(s, 0, 0, insert_every, &ev2);
    check_int("between + insert: visits the 80 that were there", ev2.visited, 80);
    check_int("between + insert: the 80 copies went in",         store_count(s), 160);

    store_destroy(s);
}

/* visit function: inserts a copy one key up (a new, larger key: a new node
   to the right), at most 1000 times */
static void insert_one_up(const record_t *r, void *ctx) {
    every_t *ev = ctx;
    ev->visited++;
    record_t copy = *r;                 /* r may move once the store grows */
    copy.reading.rh_pct += 1.0f;
    if (ev->added < 1000 && store_insert(ev->s, &copy) == 0) {
        ev->added++;
    }
}

/* visit function: inserts one 60 %RH record each time it sees a 50 */
static void fifty_adds_sixty(const record_t *r, void *ctx) {
    every_t *ev = ctx;
    ev->visited++;
    if (record_key(r) == 50) {
        record_t sixty = make(60.0f);
        if (store_insert(ev->s, &sixty) == 0) {
            ev->added++;
        }
    }
}

/* store_walk must not visit what its visits add either: neither a new node
   (a new key) nor a record added under a key it has not reached yet */
static void test_walk_inserts(void) {
    store_t *s = store_create();
    record_t r = make(50.0f);
    store_insert(s, &r);

    every_t ev = { s, 0, 0 };
    store_walk(s, insert_one_up, &ev);
    check_int("walk + insert new key: visits the 1 there was", ev.visited, 1);
    check_int("walk + insert new key: the copy went in",       store_count(s), 2);
    store_destroy(s);

    /* 10 keys (0, 2, .. 18); each visit adds the key one up, a new node:
       20 nodes passes 16, so nodes[] moves during the walk */
    s = store_create();
    for (int k = 0; k < 20; k += 2) {
        r = make((float)k);
        store_insert(s, &r);
    }
    every_t ev3 = { s, 0, 0 };
    store_walk(s, insert_one_up, &ev3);
    check_int("walk + insert 10 new keys: visits the 10 there were", ev3.visited, 10);
    check_int("walk + insert 10 new keys: the 10 went in",           store_count(s), 20);
    store_destroy(s);

    /* keys 50 and 60; seeing 50 adds a 60. The walk reaches 60 after that,
       but must visit only the 60 that was there */
    s = store_create();
    r = make(50.0f);
    store_insert(s, &r);
    r = make(60.0f);
    store_insert(s, &r);
    every_t ev2 = { s, 0, 0 };
    store_walk(s, fifty_adds_sixty, &ev2);
    check_int("walk + insert under a later key: visits the 2 there were", ev2.visited, 2);
    check_int("walk + insert under a later key: the 60 went in",          store_count(s), 3);
    store_destroy(s);
}

int main(void) {
    test_visit_inserts();
    test_walk_inserts();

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

    /* destroying an empty tree (ASSIGNMENT section 6): no crash, count 0,
       and a new store can still be made afterwards */
    store_t *empty = store_create();
    store_destroy(empty);
    check_int("destroy empty: count 0", store_count(empty), 0);
    empty = store_create();
    check_int("destroy empty: create again", empty != NULL, 1);
    store_destroy(empty);

    a = make(50.0f);
    check_int("insert", store_insert(s, &a), 0);
    check_int("1 insert: count", store_count(s), 1);

    a = make(49.0f);
    store_insert(s, &a);
    check_int("2 inserts: count", store_count(s), 2);

    for (int i = 0; i < 98; i++) {
        a = make(99.0f - i);
        store_insert(s, &a);
    }
    check_int("100 inserts: count", store_count(s), 100);

    /* NULL arguments */
    check_int("insert NULL store", store_insert(NULL, &a), -1);
    check_int("insert NULL record", store_insert(s, NULL), -1);

    /* time order: an older timestamp is refused, an equal one is fine */
    store_t *t = store_create();
    a = make(50.0f);
    a.reading.timestamp = 100;
    check_int("time: first at 100", store_insert(t, &a), 0);
    a.reading.timestamp = 99;
    check_int("time: 99 after 100 is refused", store_insert(t, &a), -1);
    check_int("time: refused record not stored", store_count(t), 1);
    a.reading.timestamp = 100;
    check_int("time: equal timestamp is accepted", store_insert(t, &a), 0);
    a.reading.timestamp = 101;
    check_int("time: later timestamp is accepted", store_insert(t, &a), 0);
    check_int("time: count 3", store_count(t), 3);
    store_destroy(t);
    check_int("count NULL", store_count(NULL), 0);

    store_destroy(s);
    store_destroy(NULL);

    test_key();
    test_find();
    test_walk();
    test_height();
    test_one_node_per_key();
    test_growth();
    test_dup_order();
    test_between();

    printf("\n%d of %d tests passed\n", total - failures, total);
    return failures ? 1 : 0;
}
