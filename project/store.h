#ifndef STORE_H
#define STORE_H

#include <stdint.h>     /* uint32_t, for the status word */
#include "sensor.h"     /* reading_t */
#include "fsm.h"        /* fsm_state_t */

/*
 * store: keeps a record of every reading, ordered by relative humidity
 * quantized to 1 %. A sorted array for now; the tree replaces it in week 8.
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
                (45.2 and 45.7 are the same)

    Takes:   two records
    Returns: negative, 0, or positive, like strcmp
    Assumes: a and b are not NULL
*/
int record_compare(const record_t *a, const record_t *b);

/*
record_key: the key a record is stored under: its humidity rounded
            down to a whole percent (45.2 and 45.7 are both 45)

    Takes:   a record (not NULL)
    Returns: the key
*/
int record_key(const record_t *r);

/*
store_visit_t: a function the store calls once per record, for
               store_walk and store_find. ctx is whatever the caller
               passed in (a counter, an array to fill, ...); the store
               only hands it back.
*/
typedef void (*store_visit_t)(const record_t *r, void *ctx);

/* store_create: a new, empty store, or NULL if none is free */
store_t *store_create(void);

/* store_destroy: gives the store back; NULL does nothing */
void store_destroy(store_t *s);

/*
store_insert: copies r into the store, in order

    Returns: 0, or -1 if s or r is NULL or the store is full
*/
int store_insert(store_t *s, const record_t *r);

/* store_count: how many records the store holds; 0 for NULL */
int store_count(const store_t *s);

/*
store_find: finds every record with this key (duplicates are common)

    Takes:   a store, a key, a visit function (may be NULL), and ctx
    Returns: how many records have that key; 0 if none or s is NULL.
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
store_height: the height of the tree, in nodes: 0 when empty, 1 with
              one record. The sorted array has no tree yet, so for now
              this is the height of the worst case, a tree that is one
              long chain: the count. The tree (week 8) gives the real one.

    Returns: the height; 0 for NULL
*/
int store_height(const store_t *s);

#endif
