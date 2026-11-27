#ifndef HT_H
#define HT_H
#include <stddef.h>

typedef struct ht ht_t;/* opaque */

/* Takes:   number of buckets
 * Returns: new, empty table with nbuckets buckets, all empty
 *          NULL if nbuckets is 0 or memory runs out
 * Assumes: the caller frees the table with ht_destroy
 */
ht_t *ht_create(size_t nbuckets);

/* Takes:   hash table t, or NULL
 * Returns: nothing- every node, buckets array and table is freed.
 *          NULL does nothing
 * Assumes: t isn't used afterwards
 */
void ht_destroy(ht_t *t);

/* Takes:   hash table t, or NULL
 *          key to add
 * Returns: 0 on complete
 *          -1 if t is NULL or memory runs out- table unchanged
 * Assumes: key is not negative
 *          t came from ht_create and hasn't been destroyed
 */
int ht_add(ht_t *t, int key);

/* Takes:   const hash table t, or NULL
 *          key to count
 * Returns: how many times the key was added to t
 *          0 if never or NULL
 * Assumes: key is not negative
 *          t came from ht_create and hasn't been destroyed
 */
size_t ht_count(const ht_t *t, int key);

/* Takes:   const hash table t, or NULL
 * Returns: number of different keys in table
 *          0 for NULL
 * Assumes: t came from ht_create and hasn't been destroyed
 */
size_t ht_size(const ht_t *t);

/* Takes:   const hash table t, or NULL
 * Returns: number of nodes in the longest chain
 *          0 if empty table or NULL
 * Assumes: t came from ht_create and hasn't been destroyed
 */
size_t ht_longest_chain(const ht_t *t);

#endif
