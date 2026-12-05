/* aux.c: the sorted dynamic array. The values live in one array on the heap
 * that starts with room for AUX_START and doubles with realloc when full.
 * aux_add appends in O(1) and aux_sort sorts once, so binary search works
 * after the sort.
 *
 * Skeleton by Claude (the struct, the signatures, the steps); the bodies
 * are mine, except Claude's `sorted` flag and lazy sort (aux_sort,
 * aux_find and aux_count_above sorting first) and the isfinite refusal in
 * aux_add. */

#include <stdlib.h>
#include <math.h>     /* isfinite */
#include "aux.h"

/* the only place the fields are visible; everyone else sees aux_t * */
struct aux {
    float *data;        /* the values on the heap: in add order until aux_sort, then smallest first */
    size_t count;       /* values held; also the index of the next free slot */
    size_t capacity;    /* room in data right now; it doubles when full */
    int sorted;         /* 1 if data is in order; aux_add clears it, aux_sort sets it */
};

/* the index of the first value that is > v, or count if there is none.
 * Used by aux_count_above.
 * Only this file can call it (static). */
static size_t upper_bound(const aux_t *a, float v) {
    size_t lo = 0;
    size_t hi = a->count;

    while ( lo < hi ) {
        size_t mid = lo + (hi - lo) / 2;

        if (a->data[mid] <= v) {
            lo = mid + 1; // mid is <= v: not the answer- skip past it
        }
        else {
            hi = mid;     // mid is > v: might be the answer- keep it
        }
    }

    return lo;
}

aux_t *aux_create(void) {

    struct aux *a = malloc(sizeof *a);

    /* out of memory */
    if (a == NULL) {
        return NULL;
    }

    /* room for AUX_START floats */
    a->data = malloc(AUX_START * sizeof *a->data);

    /* the struct worked but the array didn't: give the struct back so nothing leaks */
    if (a->data == NULL) {
        free(a);
        return NULL;
    }

    /* empty, with room for AUX_START */
    a->count = 0;
    a->capacity = AUX_START;
    a->sorted = 1;      /* an empty array is in order */

    return a;
}

void aux_destroy(aux_t *a) {
     /* nothing to free; a->data crashes on NULL */
    if (a == NULL) {
        return;
    }

    /* data first, since the pointer to it lives inside a */
    free(a->data);
    free(a);
}

int aux_add(aux_t *a, float v) {
    // nan has no place in a sorted order: it would break qsort and the
    // binary searches
    if (a == NULL || !isfinite(v)) {
        return -1;
    }

    /* full: double the room before adding */
    if (a->count >= a->capacity) {
        size_t new_cap = a->capacity * 2;

        /* realloc into second pointer */
        float *bigger = realloc(a->data, new_cap * sizeof *a->data);

        if (bigger == NULL) {
            return -1;
        }

        a->data = bigger;
        a->capacity = new_cap;
    }

    a->data[a->count] = v;     /* the next free slot */
    a->count++;                /* one more value held */
    a->sorted = 0;             /* the new value may be out of order */

    return 0;
}

/* qsort comparison: smaller float first */
static int compare_float(const void *x, const void *y) {
    float a = *(const float *)x;
    float b = *(const float *)y;
    return (a > b) - (a < b);
}

/* sorts the values in place, smallest first */
void aux_sort(aux_t *a) {
    if (a == NULL) {
        return;
    }
    qsort(a->data, a->count, sizeof *a->data, compare_float);
    a->sorted = 1;
}

int aux_find(aux_t *a, float v, size_t *index) {
    if (a == NULL || a->count == 0) {
        return -1;
    }
    if (!a->sorted) {
        aux_sort(a);    /* binary search needs order; sorts at most once per batch of adds */
    }
    size_t lo = 0;
    size_t hi = a->count;

    while ( lo < hi ) {
        size_t mid = lo + (hi - lo) / 2;

        if (a->data[mid] == v) {
            if (index != NULL) {
                *index = mid;
            }
            return 0;
        }

        else if (a->data[mid] < v) {
            lo = mid + 1; // mid is < v: not the answer- skip past it
        }

        else {
            hi = mid;     // mid is > v: might be the answer- keep it
        }
    }

   return -1;
}

size_t aux_count_above(aux_t *a, float threshold) {
    if (a == NULL) {
        return 0;
    }
    if (!a->sorted) {
        aux_sort(a);
    }

    return a->count - upper_bound(a, threshold);
}

int aux_get(const aux_t *a, size_t i, float *v) {

    if (a == NULL || v == NULL || i >= a->count) {
        return -1;
    }

    *v = a->data[i];
    return 0;
}

size_t aux_count(const aux_t *a) {
    if (a == NULL) {
        return 0;
    }

    return a->count;
}

size_t aux_capacity(const aux_t *a) {
    if (a == NULL) {
        return 0;
    }

    return a->capacity;
}
