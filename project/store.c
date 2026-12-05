/* store.c: see store.h for each function's contract
 *
 * One tree node per KEY (humidity in whole percent), not per record. Each
 * node holds a linked list of every record with that key, oldest first.
 * Steady humidity just makes one node's list longer, so the tree no longer
 * turns into one long branch: its height depends only on how many
 * different keys came in (at most 101, for 0..100 %RH).
 *
 * The records and the nodes live in two arrays on the heap (entries[] and
 * nodes[]). entries[] starts with room for STORE_START records and nodes[]
 * with room for NODE_START keys; each doubles with realloc when it is full,
 * like aux. Because realloc can move an array, the links between
 * entries and nodes are INDEXES into those arrays (-1 for none), never
 * pointers: an index is still right after the block moves. (12-04, on
 * request; before that both arrays were fixed at 1024 and had no malloc.)
 *
 * The first tree (one node per record, equal keys going right) was mine;
 * this list-per-node version was written by Claude on 12-01, on request. */

#include <stddef.h>     /* NULL */
#include <stdlib.h>     /* malloc, realloc, free */
#include <limits.h>     /* INT_MAX */
#include <math.h>       /* floor, isfinite */
#include "store.h"

#define STORE_MAX   2       /* stores that can exist at the same time */
#define STORE_START 64      /* records a new store has room for; doubles when full */
#define NODE_START  16      /* keys a new store has room for; doubles when full
                               (there are only about 101 keys, 0..100 %RH) */
#define NONE        (-1)    /* "no entry" / "no node" in a link */
#define RH_MIN      0.0f    /* store_insert refuses a humidity outside the */
#define RH_MAX      100.0f  /* sensor's range, so there are at most 101 keys */

/* one record, and the index of the next record with the same key (NONE at the end) */
struct entry {
    record_t record;
    int next;
};

/* one key: every record with that key, as a list from first to last */
struct node {
    int key;
    int first;              /* index in entries[] of the oldest record with this key */
    int last;               /* the newest: new records go after it */
    int leftChild;          /* indexes in nodes[], NONE for no child */
    int rightChild;
};

/* the only place struct store is completed: callers never see this */
struct store {
    struct entry *entries;            /* on the heap: one per record */
    struct node  *nodes;              /* on the heap: one per key; never more keys than records */
    int cap;                          /* room in entries[] right now; doubles when full */
    int node_cap;                     /* room in nodes[] right now; doubles when full */
    int n;                            /* records in use: entries[0..n-1] */
    int n_nodes;                      /* keys in use:    nodes[0..n_nodes-1] */
    int in_use;                       /* 1 if handed out, 0 if free */
    int root;                         /* index of the root node, NONE when empty */
};

/* the pool: the store structs themselves (their arrays are on the heap) */
static store_t pool[STORE_MAX];

int record_key(const record_t *r) {
    // floor: 45.0 to 45.9 are all 45
    double k = floor(r->reading.rh_pct);

    // casting nan, or a number too big for an int, is undefined: keep the
    // key in 0..100 (store_insert refuses such records anyway)
    if (!(k >= RH_MIN && k <= RH_MAX)) {           // also true for nan
        return (k > RH_MAX) ? (int) RH_MAX : (int) RH_MIN;
    }
    return (int) k;
}

int record_compare(const record_t *a, const record_t *b) {
    int ka = record_key(a);
    int kb = record_key(b);

    // -1, 0 or 1; subtracting could overflow on a huge key
    return (ka > kb) - (ka < kb);
}

store_t *store_create(void) {
    for (int i = 0; i < STORE_MAX; i++) {
        if (!pool[i].in_use) {
            /* room for STORE_START records and NODE_START keys */
            struct entry *e = malloc(STORE_START * sizeof *e);
            struct node *nd = malloc(NODE_START * sizeof *nd);

            /* one worked and the other didn't: give back what worked */
            if (e == NULL || nd == NULL) {
                free(e);
                free(nd);
                return NULL;
            }

            pool[i].entries = e;
            pool[i].nodes = nd;
            pool[i].cap = STORE_START;
            pool[i].node_cap = NODE_START;
            pool[i].in_use = 1;
            pool[i].n = 0;
            pool[i].n_nodes = 0;
            pool[i].root = NONE;
            return &pool[i];
        }
    }
    return NULL;
}

void store_destroy(store_t *s) {
    // NULL, or already given back: nothing to free (freeing twice would crash)
    if (s == NULL || !s->in_use) {
        return;
    }

    free(s->entries);
    free(s->nodes);
    s->entries = NULL;
    s->nodes = NULL;
    s->cap = 0;
    s->node_cap = 0;
    s->in_use = 0;
    s->n = 0;
    s->n_nodes = 0;
    s->root = NONE;
}

/* takes the next free node for this key, with an empty list, and returns its
 * index. Never fails: store_insert made room in nodes[] first. */
static int new_node(store_t *s, int key) {
    int idx = s->n_nodes;
    s->n_nodes++;
    struct node *nd = &s->nodes[idx];
    nd->key = key;
    nd->first = NONE;
    nd->last = NONE;
    nd->leftChild = NONE;
    nd->rightChild = NONE;
    return idx;
}

/* the room an array should grow to: start if it has none, else double.
 * Returns -1 if doubling would overflow an int. */
static int next_cap(int cap, int start) {
    if (cap == 0) {
        return start;
    }
    if (cap > INT_MAX / 2) {
        return -1;
    }
    return cap * 2;
}

/* doubles the room in entries[]. Returns 0, or -1 if memory ran out (the
 * array and cap are then as they were). */
static int grow_entries(store_t *s) {
    int new_cap = next_cap(s->cap, STORE_START);
    if (new_cap < 0) {
        return -1;
    }
    /* realloc into a second pointer: on failure the old block is still ours */
    struct entry *bigger = realloc(s->entries, (size_t)new_cap * sizeof *bigger);
    if (bigger == NULL) {
        return -1;
    }
    s->entries = bigger;
    s->cap = new_cap;
    return 0;
}

/* the same for nodes[] */
static int grow_nodes(store_t *s) {
    int new_cap = next_cap(s->node_cap, NODE_START);
    if (new_cap < 0) {
        return -1;
    }
    struct node *bigger = realloc(s->nodes, (size_t)new_cap * sizeof *bigger);
    if (bigger == NULL) {
        return -1;
    }
    s->nodes = bigger;
    s->node_cap = new_cap;
    return 0;
}

int store_insert(store_t *s, const record_t *r) {
    // a store that was destroyed has no arrays: refuse it
    if (s == NULL || r == NULL || !s->in_use) {
        return -1;
    }

    // a humidity outside 0..100 %RH (or nan) is refused: the sensor can't
    // read it, and it keeps the tree at 101 keys at most, so the recursive
    // walk and height can't go deeper than that
    float rh = r->reading.rh_pct;
    if (!isfinite(rh) || rh < RH_MIN || rh > RH_MAX) {
        return -1;
    }

    // a copy: r might point into entries[] itself (a record from a visit
    // callback), and growing entries[] below would free what r points at
    record_t rec = *r;
    r = &rec;

    // store_between binary-searches entries[] by time, so they must stay in
    // time order: refuse a record older than the one before it
    if (s->n > 0 && r->reading.timestamp < s->entries[s->n - 1].record.reading.timestamp) {
        return -1;
    }

    // full: double the room first. Nothing has changed yet, so a failure
    // here leaves the store as it was. nodes[] grows on its own, only when
    // it is full (this insert may not even need a new node, but checking
    // that would take a search; it happens at most 3 times, 16 -> 128)
    if (s->n == s->cap && grow_entries(s) != 0) {
        return -1;
    }
    if (s->n_nodes == s->node_cap && grow_nodes(s) != 0) {
        return -1;
    }

    // 1: the record goes into the next free entry
    int e = s->n;
    s->entries[e].record = *r;
    s->entries[e].next = NONE;
    s->n++;

    // 2: find the node for this key, or add one where the search ends
    int key = record_key(r);
    int nd;

    if (s->root == NONE) {
        nd = new_node(s, key);
        s->root = nd;
    }
    else {
        int current = s->root;
        while (1) {
            // record_compare decides the order (ASSIGNMENT: one comparison
            // function). Every node already holds at least one record, so
            // its first record stands for its key.
            int cmp = record_compare(r, &s->entries[s->nodes[current].first].record);
            if (cmp < 0) {
                if (s->nodes[current].leftChild == NONE) {
                    int made = new_node(s, key);
                    s->nodes[current].leftChild = made;
                    nd = made;
                    break;
                }
                current = s->nodes[current].leftChild;
            }
            else if (cmp > 0) {
                if (s->nodes[current].rightChild == NONE) {
                    int made = new_node(s, key);
                    s->nodes[current].rightChild = made;
                    nd = made;
                    break;
                }
                current = s->nodes[current].rightChild;
            }
            else {
                nd = current;   // this key is already in the tree
                break;
            }
        }
    }

    // 3: add the record at the END of that key's list, so the list stays
    //    oldest first (insert order)
    if (s->nodes[nd].first == NONE) {
        s->nodes[nd].first = e;
    }
    else {
        s->entries[s->nodes[nd].last].next = e;
    }
    s->nodes[nd].last = e;

    return 0;
}

int store_count(const store_t *s) {
    if (s == NULL) {
        return 0;
    }

    return s->n;
}

/* calls visit on every record in one node's list, oldest first;
   returns how many there were */
/* visits node nd's records, only those with an index below end (the
   count when the caller started). Records are added at the end of
   entries[] and of their list, so the first index at or past end is a
   record a visit added: stop there, or a visit that inserts could make
   the list never end */
static int visit_list(const store_t *s, int nd, int end, store_visit_t visit, void *ctx) {
    int count = 0;
    for (int e = s->nodes[nd].first; e != NONE && e < end; e = s->entries[e].next) {
        if (visit != NULL) {
            visit(&s->entries[e].record, ctx);
        }
        count++;
    }
    return count;
}

int store_find(const store_t *s, int key, store_visit_t visit, void *ctx) {
    if (s == NULL) {
        return 0;
    }

    // a normal BST search: each key is in at most one node
    int current = s->root;
    while (current != NONE) {
        if (key < s->nodes[current].key) {
            current = s->nodes[current].leftChild;
        }
        else if (key > s->nodes[current].key) {
            current = s->nodes[current].rightChild;
        }
        else {
            return visit_list(s, current, s->n, visit, ctx);
        }
    }
    return 0;   // not in the tree
}

/* n_end and nodes_end: the counts when store_walk started. Nodes are
   added at the end of nodes[], so a node at or past nodes_end (and all
   below it) was added by a visit: skip it */
static void walk_node(const store_t *s, int nd, int n_end, int nodes_end,
                      store_visit_t visit, void *ctx) {
    if (nd == NONE || nd >= nodes_end) {
        return;
    }
    // smaller keys, then this key's records, then larger keys
    walk_node(s, s->nodes[nd].leftChild, n_end, nodes_end, visit, ctx);
    visit_list(s, nd, n_end, visit, ctx);
    walk_node(s, s->nodes[nd].rightChild, n_end, nodes_end, visit, ctx);
}

void store_walk(const store_t *s, store_visit_t visit, void *ctx) {

    if (s == NULL || visit == NULL) {
        return;
    }
    walk_node(s, s->root, s->n, s->n_nodes, visit, ctx);
}

void store_between(const store_t *s, time_t t0, time_t t1, store_visit_t visit, void *ctx) {
    if (s == NULL || visit == NULL) {
        return;
    }

    /* binary search: the first entry with timestamp >= t0 */
    int lo = 0;
    int hi = s->n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (s->entries[mid].record.reading.timestamp < t0) {
            lo = mid + 1;
        }
        else {
            hi = mid;
        }
    }

    /* visit forward until past t1, but only the records there were when we
       started: a visit that inserts would otherwise never reach the end */
    int end = s->n;
    for (int i = lo; i < end && s->entries[i].record.reading.timestamp <= t1; i++) {
        visit(&s->entries[i].record, ctx);
    }
}

static int node_height(const store_t *s, int nd) {
    if (nd == NONE) {
        return 0;
    }
    int left = node_height(s, s->nodes[nd].leftChild);
    int right = node_height(s, s->nodes[nd].rightChild);
    int longer;
    if (left > right) {
        longer = left;
    }
    else {
        longer = right;
    }
    return longer + 1;
}

int store_height(const store_t *s) {

    if (s == NULL) {
        return 0;
    }

    return node_height(s, s->root);
}
