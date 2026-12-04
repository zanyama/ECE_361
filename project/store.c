/* store.c: see store.h for each function's contract
 *
 * One tree node per KEY (humidity in whole percent), not per record. Each
 * node holds a linked list of every record with that key, oldest first.
 * Steady humidity just makes one node's list longer, so the tree no longer
 * turns into one long branch: its height depends only on how many
 * different keys came in (at most 101, for 0..100 %RH).
 *
 * No malloc: the records and the nodes both come from arrays inside
 * struct store, handed out in order.
 *
 * The first tree (one node per record, equal keys going right) was mine;
 * this list-per-node version was written by Claude on 12-01, on request. */

#include <stddef.h>     /* NULL */
#include <math.h>       /* floor */
#include "store.h"

#define STORE_MAX   2       /* stores that can exist at the same time */
#define STORE_CAP   1024    /* records one store can hold; REPORT_MAX in
                               report.h must be at least this */

/* one record, and the next record with the same key (NULL at the end) */
struct entry {
    record_t record;
    struct entry *next;
};

/* one key: every record with that key, as a list from first to last */
struct node {
    int key;
    struct entry *first;    /* oldest record with this key */
    struct entry *last;     /* newest: new records go after it */
    struct node *leftChild;
    struct node *rightChild;
};

/* the only place struct store is completed: callers never see this */
struct store {
    struct entry entries[STORE_CAP];  /* one per record */
    struct node  nodes[STORE_CAP];    /* one per key; never more keys than records */
    int n;                            /* records in use: entries[0..n-1] */
    int n_nodes;                      /* keys in use:    nodes[0..n_nodes-1] */
    int in_use;                       /* 1 if handed out, 0 if free */
    struct node *root;
};

/* the pool: every store that can ever exist (no malloc) */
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
            pool[i].in_use = 1;
            pool[i].n = 0;
            pool[i].n_nodes = 0;
            pool[i].root = NULL;
            return &pool[i];
        }
    }
    return NULL;
}

void store_destroy(store_t *s) {
    if (s == NULL) {
        return;
    }

    s->in_use = 0;
    s->n = 0;
    s->n_nodes = 0;
    s->root = NULL;
}

/* takes the next free node from the pool for this key, with an empty list */
static struct node *new_node(store_t *s, int key) {
    struct node *nd = &s->nodes[s->n_nodes];
    s->n_nodes++;
    nd->key = key;
    nd->first = NULL;
    nd->last = NULL;
    nd->leftChild = NULL;
    nd->rightChild = NULL;
    return nd;
}

int store_insert(store_t *s, const record_t *r) {
    if (s == NULL || r == NULL || s->n == STORE_CAP) {
        return -1;
    }

    // store_between binary-searches entries[] by time, so they must stay in
    // time order: refuse a record older than the one before it
    if (s->n > 0 && r->reading.timestamp < s->entries[s->n - 1].record.reading.timestamp) {
        return -1;
    }

    // 1: the record goes into the next free entry
    struct entry *e = &s->entries[s->n];
    e->record = *r;
    e->next = NULL;
    s->n++;

    // 2: find the node for this key, or add one where the search ends
    int key = record_key(r);
    struct node *nd;

    if (s->root == NULL) {
        nd = new_node(s, key);
        s->root = nd;
    }
    else {
        struct node *current = s->root;
        while (1) {
            // record_compare decides the order (ASSIGNMENT: one comparison
            // function). Every node already holds at least one record, so
            // its first record stands for its key.
            int cmp = record_compare(r, &current->first->record);
            if (cmp < 0) {
                if (current->leftChild == NULL) {
                    current->leftChild = new_node(s, key);
                    nd = current->leftChild;
                    break;
                }
                current = current->leftChild;
            }
            else if (cmp > 0) {
                if (current->rightChild == NULL) {
                    current->rightChild = new_node(s, key);
                    nd = current->rightChild;
                    break;
                }
                current = current->rightChild;
            }
            else {
                nd = current;   // this key is already in the tree
                break;
            }
        }
    }

    // 3: add the record at the END of that key's list, so the list stays
    //    oldest first (insert order)
    if (nd->first == NULL) {
        nd->first = e;
    }
    else {
        nd->last->next = e;
    }
    nd->last = e;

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
static int visit_list(const struct node *nd, store_visit_t visit, void *ctx) {
    int count = 0;
    for (const struct entry *e = nd->first; e != NULL; e = e->next) {
        if (visit != NULL) {
            visit(&e->record, ctx);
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
    const struct node *current = s->root;
    while (current != NULL) {
        if (key < current->key) {
            current = current->leftChild;
        }
        else if (key > current->key) {
            current = current->rightChild;
        }
        else {
            return visit_list(current, visit, ctx);
        }
    }
    return 0;   // not in the tree
}

static void walk_node(const struct node *nd, store_visit_t visit, void *ctx) {
    if (nd == NULL) {
        return;
    }
    // smaller keys, then this key's records, then larger keys
    walk_node(nd->leftChild, visit, ctx);
    visit_list(nd, visit, ctx);
    walk_node(nd->rightChild, visit, ctx);
}

void store_walk(const store_t *s, store_visit_t visit, void *ctx) {

    if (s == NULL || visit == NULL) {
        return;
    }
    walk_node(s->root, visit, ctx);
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

static int node_height(const struct node *nd) {
    if (nd == NULL) {
        return 0;
    }
    int left = node_height(nd->leftChild);
    int right = node_height(nd->rightChild);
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

    return node_height(s->root);
}
