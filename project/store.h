#ifndef STORE_H
#define STORE_H

#include <stdint.h>     /* uint32_t, for the status word */
#include "sensor.h"     /* reading_t */
#include "fsm.h"        /* fsm_state_t */

/*
 * store: keeps a record of every reading, ordered by relative humidity
 * quantized to 1 %, in a binary search tree with one node per key. Each
 * node keeps a list of its records in insert order (oldest first).
 */

/* one tick: the reading, the state at that moment, and the status word */
typedef struct {
    reading_t   reading;
    fsm_state_t state;
    uint32_t    status;
} record_t;

/* opaque: only store.c knows what is inside */
typedef struct store store_t;

/*
record_compare: orders two records by humidity, in whole percent
                (45.2 and 45.7 are the same), using record_key (so
                a humidity outside 0..100 compares as 0 or 100)

    Takes:   two records
    Returns: negative, 0, or positive, like strcmp. 0 whenever the keys
             are equal (no tie-break): the tree keeps one node per key, and
             store_find compares keys the same way.
    Assumes: a and b are not NULL
*/
int record_compare(const record_t *a, const record_t *b);

/*
record_key: the key a record is stored under: its humidity rounded
            down to a whole percent (45.2 and 45.7 are both 45).
            A humidity below 0 gives 0, above 100 gives 100, and nan
            gives 0 (store_insert refuses those, so only a record
            that was never stored can hit this)

    Takes:   a record (not NULL)
    Returns: the key
*/
int record_key(const record_t *r);

/*
store_visit_t: a function the store calls once per record, for
               store_walk, store_find and store_between. It may insert
               into the store; the records it adds are not visited in
               that same call. But r points into the store's own array,
               which an insert may move: copy *r first if it is needed
               after a store_insert. ctx is whatever the caller
               passed in (a counter, an array to fill, ...); the store
               only hands it back.
*/
typedef void (*store_visit_t)(const record_t *r, void *ctx);

/* store_create: a new, empty store, or NULL if none is free or memory runs out */
store_t *store_create(void);

/* store_destroy: gives the store back and frees its arrays; NULL, or a store
   already given back, does nothing. After this, s must not be used again:
   store_insert refuses it, but if store_create has handed the same slot out
   again, s now IS that new store. */
void store_destroy(store_t *s);

/*
store_insert: copies r into the store, in order

    Returns: 0, or -1 if s or r is NULL, s was destroyed, r's humidity is
             nan or outside 0..100 %RH (so there are at most 101 keys),
             memory ran out while the store grew,
             or r's timestamp is older than the last record's (equal is fine).
             store_between needs the records in time order, so the store keeps
             them that way. The store has no fixed size: it starts with room
             for 64 records and doubles when full. On -1 it is unchanged.
*/
int store_insert(store_t *s, const record_t *r);

/* store_count: how many records the store holds; 0 for NULL */
int store_count(const store_t *s);

/*
store_find: finds every record with this key (duplicates are common)

    Takes:   a store, a key, a visit function (may be NULL), and ctx
    Returns: how many records had that key when the call started (the
             ones visited; a visit may add more); 0 if none or s is NULL.
             Calls visit(record, ctx) once for each one, in insert order.
*/
int store_find(const store_t *s, int key, store_visit_t visit, void *ctx);

/*
store_walk: visits every record in key order (in-order walk)

    Takes:   a store, a visit function, and ctx
    Returns: nothing. Does nothing if s or visit is NULL.
             Records with the same key come in insert order.
*/
void store_walk(const store_t *s, store_visit_t visit, void *ctx);

/*
store_between: visits every record with t0 <= timestamp <= t1, oldest first

    Takes:   a store, the window t0 and t1 (Unix timestamps), a visit
             function, and ctx
    Returns: nothing. Does nothing if s or visit is NULL, or if t0 is after t1.
             Binary search for t0 over the records in the order they were
             inserted, then a read forward: O(log n + m) for m records in the
             window. No sort is needed.
    Assumes: records are in time order (main inserts one per tick, and
             store_insert refuses an older timestamp), so the timestamps
             never go down. Both ends are included.
*/
void store_between(const store_t *s, time_t t0, time_t t1, store_visit_t visit, void *ctx);

/*
store_height: the height of the tree, in nodes (one node per key): 0
              when empty, 1 with one key, however many records share it.
              The tree is not balanced: keys that only rise (or only
              fall) make one long chain, height = number of keys (at
              most 101 for 0..100 %RH).

    Returns: the height; 0 for NULL
*/
int store_height(const store_t *s);

#endif
