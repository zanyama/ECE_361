/* store.c: see store.h for each function's contract */

#include <stddef.h>     /* NULL */
#include <math.h>       /* floor */
#include "store.h"

#define STORE_MAX   2       /* stores that can exist at the same time */
#define STORE_CAP   1024    /* records one store can hold; REPORT_MAX in
                                   report.h must be at least this */


struct node {
    record_t record;
    struct node *leftChild;
    struct node *rightChild;
};

/* the only place struct store is completed: callers never see this */
struct store {
    struct node nodes[STORE_CAP];
    int n;                          /* records in use: nodes[0..n-1] */
    int in_use;                     /* 1 if handed out, 0 if free */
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

    return ka - kb;
}

store_t *store_create(void) {
    for (int i = 0; i < STORE_MAX; i++) {
        if (!pool[i].in_use) {
            pool[i].in_use = 1;
            pool[i].n = 0;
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
    s->root = NULL;
}

int store_insert(store_t *s, const record_t *r) {
    if (s == NULL || r == NULL || s->n == STORE_CAP) {
        return -1;
    }

    struct node *newNode = &s->nodes[s->n];
    newNode->record = *r;
    newNode->leftChild  = NULL;
    newNode->rightChild = NULL;

    if (s->root == NULL) {
        s->root = newNode;
        s->n++;
        return 0;
    }

    struct node *current = s->root;
    struct node *parent;

    while(1) {
        parent = current; // remember where we came from

        /* smaller, go left: */
        if (record_compare(r, &parent->record) < 0) {
            current = current->leftChild;
            if (current == NULL) {
                parent->leftChild = newNode;
                s->n++;
                return 0;
            }
        }
        /* greater than or equal, go right */
        else {
            current = current->rightChild;
            if (current == NULL) {
                parent->rightChild = newNode;
                s->n++;
                return 0;
            }
        }
    }
}

int store_count(const store_t *s) {
    if (s == NULL) {
        return 0;
    }

    return s->n;
}


int store_find(const store_t *s, int key, store_visit_t visit, void *ctx) {
    if (s == NULL) {
        return 0;
    }
    int found = 0;
    struct node *current = s->root;
    while (current != NULL) {
        int k = record_key(&current->record);
        if (key < k) {
            current = current->leftChild;
        }
        else if (key > k) {
            current = current->rightChild;
        }
        else {
            found ++;
            if (visit != NULL) {
                visit(&current->record, ctx);
            }
            current = current->rightChild;
        }
    }
    return found;
}
static void walk_node(const struct node *n, store_visit_t visit, void *ctx) {
    if (n == NULL) {
        return;
    }
    // walk left
    walk_node(n->leftChild, visit, ctx);
    visit(&n->record, ctx);
    // walk right
    walk_node(n->rightChild, visit, ctx);
}

void store_walk(const store_t *s, store_visit_t visit, void *ctx) {

    if (s == NULL || visit == NULL) {
        return;
    }
    walk_node(s->root, visit, ctx);
}

static int node_height(const struct node *n) {
    if (n == NULL) {
        return 0;
    }
    int left = node_height(n->leftChild);
    int right = node_height(n->rightChild);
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
