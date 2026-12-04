/* store.c: see store.h for each function's contract
 *
 * One tree node per KEY (humidity in whole percent), not per record. Each
 * node holds a linked list of every record with that key, oldest first.
 * Steady humidity just makes one node's list longer, so the tree no longer
 * turns into one long branch: its height depends only on how many
 * different keys came in (at most 101, for 0..100 %RH).
 *
 * The records and the nodes live in two arrays on the heap (entries[] and
 * nodes[]) that start with room for STORE_START and double with realloc when
 * full, like aux. Because realloc can move an array, the links between
 * entries and nodes are INDEXES into those arrays (-1 for none), never
 * pointers: an index is still right after the block moves. (12-04, on
 * request; before that both arrays were fixed at 1024 and had no malloc.)
 *
 * The first tree (one node per record, equal keys going right) was mine;
 * this list-per-node version was written by Claude on 12-01, on request. */

#include <stddef.h>     /* NULL */
#include <stdlib.h>     /* malloc, realloc, free */
#include <limits.h>     /* INT_MAX */
#include <math.h>       /* floor */
#include "store.h"

#define STORE_MAX   2       /* stores that can exist at the same time */
#define STORE_START 64      /* records (and keys) a new store has room for;
                               it doubles when full */
#define NONE        (-1)    /* "no entry" / "no node" in a link */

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
    int cap;                          /* room in BOTH arrays right now; doubles when full */
    int n;                            /* records in use: entries[0..n-1] */
    int n_nodes;                      /* keys in use:    nodes[0..n_nodes-1] */
    int in_use;                       /* 1 if handed out, 0 if free */
    int root;                         /* index of the root node, NONE when empty */
};

/* the pool: the store structs themselves (their arrays are on the heap) */
static store_t pool[STORE_MAX];

int record_key(const record_t *r) {
    // floor: 45.0 to 45.9 are all 45
    int k = (int) floor(r->reading.rh_pct);
    return k;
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
            /* room for STORE_START records and keys */
            struct entry *e = malloc(STORE_START * sizeof *e);
            struct node *nd = malloc(STORE_START * sizeof *nd);

            /* one worked and the other didn't: give back what worked */
            if (e == NULL || nd == NULL) {
                free(e);
                free(nd);
                return NULL;
            }

            pool[i].entries = e;
            pool[i].nodes = nd;
            pool[i].cap = STORE_START;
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
    if (s == NULL) {
        return;
    }

    free(s->entries);
    free(s->nodes);
    s->entries = NULL;
    s->nodes = NULL;
    s->cap = 0;
    s->in_use = 0;
    s->n = 0;
    s->n_nodes = 0;
    s->root = NONE;
}

/* takes the next free node for this key, with an empty list, and returns its
 * index. Never fails: there are never more keys than records, and store_insert
 * made room for the record first. */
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

/* doubles the room in both arrays. Returns 0, or -1 if memory ran out (the
 * store is still good and has the room it had). */
static int grow(store_t *s) {
    if (s->cap > INT_MAX / 2) {
        return -1;
    }
    int new_cap = s->cap * 2;

    /* realloc into second pointers: on failure the old blocks are still ours */
    struct entry *e = realloc(s->entries, (size_t)new_cap * sizeof *e);
    if (e == NULL) {
        return -1;
    }
    s->entries = e;     /* the old block may be gone: keep the new pointer now */

    struct node *nd = realloc(s->nodes, (size_t)new_cap * sizeof *nd);
    if (nd == NULL) {
        return -1;      /* entries is bigger than cap says: harmless */
    }
    s->nodes = nd;

    s->cap = new_cap;
    return 0;
}

int store_insert(store_t *s, const record_t *r) {
    if (s == NULL || r == NULL) {
        return -1;
    }

    // store_between binary-searches entries[] by time, so they must stay in
    // time order: refuse a record older than the one before it
    if (s->n > 0 && r->reading.timestamp < s->entries[s->n - 1].record.reading.timestamp) {
        return -1;
    }

    // full: double the room first. Nothing has changed yet, so a failure
    // here leaves the store as it was
    if (s->n == s->cap && grow(s) != 0) {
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
static int visit_list(const store_t *s, int nd, store_visit_t visit, void *ctx) {
    int count = 0;
    for (int e = s->nodes[nd].first; e != NONE; e = s->entries[e].next) {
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
            return visit_list(s, current, visit, ctx);
        }
    }
    return 0;   // not in the tree
}

static void walk_node(const store_t *s, int nd, store_visit_t visit, void *ctx) {
    if (nd == NONE) {
        return;
    }
    // smaller keys, then this key's records, then larger keys
    walk_node(s, s->nodes[nd].leftChild, visit, ctx);
    visit_list(s, nd, visit, ctx);
    walk_node(s, s->nodes[nd].rightChild, visit, ctx);
}

void store_walk(const store_t *s, store_visit_t visit, void *ctx) {

    if (s == NULL || visit == NULL) {
        return;
    }
    walk_node(s, s->root, visit, ctx);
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

    /* visit forward until past t1 */
    for (int i = lo; i < s->n && s->entries[i].record.reading.timestamp <= t1; i++) {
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
