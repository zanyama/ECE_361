/* aux.h: a sorted dynamic array of humidity readings (%RH) with binary search.
 * main adds each reading as it runs and sorts once at the end; binary search
 * then answers questions like "how many readings were above 70 %RH". aux_t is opaque: other files hold an
 * aux_t * but can only use it through these functions. (interface by Claude) */

#ifndef AUX_H
#define AUX_H

#include <stddef.h>

/* room at first; doubles when full */
#define AUX_START 4

/* opaque */
typedef struct aux aux_t;

/* Takes:   nothing.
 * Returns: a new, empty array with room for AUX_START values,
 *          or NULL if memory runs out (nothing is leaked).
 * Assumes: the caller frees it later with aux_destroy. */
aux_t   *aux_create(void);

/* Takes:   an array from aux_create, or NULL.
 * Returns: nothing. Frees the array and its values; NULL does nothing. */
void    aux_destroy(aux_t *a);

/* Takes:   an array and a value to add.
 * Returns: 0 on success; -1 if a is NULL, v is nan or inf, or memory runs out.
 *          The value goes at the end of the array, not in sorted order: O(1).
 *          Doubles the room first if full.
 *          On -1 the array is unchanged. */
int     aux_add(aux_t *a, float v);

/* Takes:   an array from aux_create, or NULL.
 * Returns: nothing. Sorts the values in place, smallest first: O(n log n).
 *          NULL does nothing. Calling it is optional for aux_find and
 *          aux_count_above: they sort first if an aux_add came after the last
 *          sort. aux_get does not, so call it before reading by index. */
void    aux_sort(aux_t *a);

/* Takes:   an array, a value to look for, and where to put its index (may be NULL).
 * Returns: 0 if v is in the array, storing one index where it sits in *index;
 *          -1 if it isn't, or a is NULL or empty, and *index is unchanged.
 *          Binary search: O(log n). If an aux_add came after the last sort,
 *          it sorts first (once; later calls skip it), so it is not const. */
int     aux_find(aux_t *a, float v, size_t *index);

/* Takes:   an array and a threshold.
 * Returns: how many values are strictly greater than threshold; 0 for NULL.
 *          Binary search: O(log n). Sorts first if an aux_add came after the
 *          last sort, so it is not const. */
size_t  aux_count_above(aux_t *a, float threshold);

/* Takes:   an array, an index, and where to put the value.
 * Returns: 0 and stores the value at index i in *v;
 *          -1 if a or v is NULL or i is out of range, and *v is unchanged.
 *          It reads the array as it is: 0 is the smallest only after aux_sort,
 *          and before that it is the first value added. It never sorts. */
int     aux_get(const aux_t *a, size_t i, float *v);

/* Takes:   an array.
 * Returns: how many values it holds; 0 for NULL. */
size_t  aux_count(const aux_t *a);

/* Takes:   an array.
 * Returns: how many values fit right now before it must grow; 0 for NULL. */
size_t  aux_capacity(const aux_t *a);

#endif
