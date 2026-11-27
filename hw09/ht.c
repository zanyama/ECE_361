#include "ht.h"
#include <stdlib.h>

struct node {
    int key;
    size_t count;
    struct node *next;
};

struct ht {
    struct node **buckets;
    size_t nbuckets;
    size_t size;
};


ht_t *ht_create(size_t nbuckets) {
    if (nbuckets == 0) {
        return NULL;
    }

    ht_t *newTable = malloc(sizeof(ht_t));
    if (newTable == NULL) {
        return NULL;
    }

    newTable->buckets = calloc(nbuckets, sizeof *newTable->buckets);
    if (newTable->buckets == NULL) {
        free(newTable);
        return NULL;
    }
    newTable->nbuckets = nbuckets;
    newTable->size = 0;

    return newTable;
}

void ht_destroy(ht_t *t) {
    if (t == NULL) {
        return;
    }
    for (size_t i = 0; i < t->nbuckets; i++) {
        struct node *current = t->buckets[i];
        while (current != NULL) {
            struct node *next = current->next;
            free(current);
            current = next;
        }
    }
    free(t->buckets);
    free(t);
}

