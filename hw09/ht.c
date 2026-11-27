/* ht.c: a hash table that counts how often each key was added.
 *
 * Separate chaining: the table is an array of nbuckets "buckets".
 * Each bucket is the head pointer of a linked list (a "chain") of
 * the keys that land in it. Key k always lands in bucket k % nbuckets,
 * so finding k only means walking that one short chain.
 *
 * Example, 10 buckets, after adding 12 5 22 5:
 *   buckets[2] -> [22 | 1] -> [12 | 1] -> NULL   (22 added last, so in front)
 *   buckets[5] -> [ 5 | 2] -> NULL               (5 added twice: one node, count 2)
 *   every other bucket is NULL (empty chain)
 *
 * The structs are complete only in this file, so code that uses ht.h
 * can hold an ht_t * but can't see or touch the fields (opaque type).
 */
#include "ht.h"
#include <stdlib.h>

/* One node in a chain: one distinct key and its tally. */
struct node {
    int key;            /* the key this node stands for */
    size_t count;       /* how many times key was added (not the chain length) */
    struct node *next;  /* next node in the same chain, NULL at the end */
};

/* The table the caller holds. */
struct ht {
    struct node **buckets;  /* array of nbuckets chain heads; each is a
                               struct node *, NULL when the chain is empty */
    size_t nbuckets;        /* how many buckets: used in key % nbuckets */
    size_t size;            /* number of different keys (nodes) in the table,
                               kept up to date by ht_add so ht_size is O(1) */
};


/* Builds an empty table: first the struct, then the bucket array. */
ht_t *ht_create(size_t nbuckets) {
    /* 0 buckets is invalid: key % 0 would divide by zero */
    if (nbuckets == 0) {
        return NULL;
    }

    /* allocate the table struct itself (buckets, nbuckets, size) */
    ht_t *newTable = malloc(sizeof(ht_t));
    if (newTable == NULL) {
        return NULL;    /* nothing allocated yet, so nothing to free */
    }

    /* allocate the bucket array: nbuckets pointers, one per chain.
     * calloc zeroes the memory, so every bucket starts as NULL (empty) */
    newTable->buckets = calloc(nbuckets, sizeof *newTable->buckets);
    if (newTable->buckets == NULL) {
        /* only the struct exists: free it by hand. Not ht_destroy, since
         * buckets is NULL and nbuckets isn't set, so it would read garbage */
        free(newTable);
        return NULL;
    }

    /* fill in the rest: remember the bucket count, no keys yet */
    newTable->nbuckets = nbuckets;
    newTable->size = 0;

    return newTable;
}

/* Frees inside-out: every node, then the bucket array, then the table.
 * Freeing the array first would lose the only pointers to the nodes. */
void ht_destroy(ht_t *t) {
    /* the spec says destroying NULL does nothing */
    if (t == NULL) {
        return;
    }

    /* visit every bucket, including the empty ones */
    for (size_t i = 0; i < t->nbuckets; i++) {
        /* start at the head of this bucket's chain */
        struct node *current = t->buckets[i];

        /* free each node in the chain; an empty bucket skips the loop */
        while (current != NULL) {
            /* save next BEFORE freeing: after free(current),
             * reading current->next would be a use-after-free */
            struct node *next = current->next;
            free(current);
            current = next;     /* step to the saved node */
        }
    }

    /* all nodes are gone: now the array of heads, then the table */
    free(t->buckets);
    free(t);
}

/* Counts one more of key: bump its node if it exists, otherwise
 * put a new node with count 1 at the front of its chain. */
int ht_add(ht_t *t, int key) {
    /* no table: fail, nothing changes */
    if (t == NULL) {
        return -1;
    }

    /* which bucket key belongs in (key is never negative, so 0..nbuckets-1) */
    size_t b = key % t->nbuckets;

    /* walk that chain with a local pointer, so the head in the table stays put */
    struct node *current = t->buckets[b];
    while (current != NULL) {
        /* key already in the table: one more of it, no new node */
        if (current->key == key) {
            current->count ++;

            return 0;
        }
        current = current->next;    /* not this one: try the next node */
    }

    /* reached NULL without a match: key is new, so make its node */
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        return -1;      /* out of memory: nothing was linked in, table unchanged */
    }
    n->key = key;
    n->count = 1;       /* added once so far */

    /* insert at the front. Order matters: point n at the old head first,
     * THEN make n the head. The other way round, n->next would point to
     * n itself and the rest of the chain would be lost. */
    n->next = t->buckets[b];
    t->buckets[b] = n;

    /* one more different key (only here, not when a count goes up) */
    t->size++;

    return 0;
}

/* How many times key was added: find its node and return its count. */
size_t ht_count(const ht_t *t, int key) {
    /* no table: no keys */
    if (t == NULL) {
        return 0;
    }

    /* same bucket ht_add would have put key in */
    size_t b = key % t->nbuckets;

    /* walk that chain; const because counting only reads */
    const struct node *current = t->buckets[b];
    while (current != NULL) {
        /* found it: its count is the answer */
        if (current->key == key) {
            return current->count;
        }
        current = current->next;    /* not this one: try the next node */
    }

    /* walked the whole chain, no match: key was never added */
    return 0;
}


/* Number of different keys. ht_add keeps t->size up to date,
 * so this just reads it instead of walking every chain. */
size_t ht_size(const ht_t *t) {
    /* no table: no keys */
    if (t == NULL) {
        return 0;
    }
    return t->size;
}


/* Length (in nodes) of the longest chain: walk every bucket,
 * count its nodes, keep the biggest. Counts nodes, not their
 * count fields: adding 5 three times is one node, a chain of 1. */
size_t ht_longest_chain(const ht_t *t) {
    /* no table, or no keys: every chain is empty, so 0 */
    if (t == NULL || t->size == 0) {
        return 0;
    }

    /* longest chain seen so far */
    size_t biggestCount = 0;

    /* visit every bucket */
    for (size_t i = 0; i < t->nbuckets; i++) {
        /* start at the head of this chain, length 0 so far */
        const struct node *current = t->buckets[i];
        size_t len = 0;

        /* count the nodes in this chain; an empty bucket stays 0 */
        while (current != NULL) {
            len++;
            current = current->next;
        }

        /* longer than any chain before it? remember it */
        if (len > biggestCount) {
            biggestCount = len;
        }
    }
    return biggestCount;
}
