# HW9: a hash table that counts keys, with separate chaining

## What it does
- ht.h / ht.c: ht_t, a hash table of non-negative int keys that counts
  how many times each key was added. It has nbuckets buckets; key k goes
  in bucket k % nbuckets, and each bucket is the head of a linked list
  (a chain) of the different keys that landed there. Adding a key that is
  already in its chain adds 1 to its count; a new key gets a new node
  with count 1 at the front of the chain. struct ht (the bucket array,
  nbuckets, and the number of different keys) and struct node (key,
  count, next) are complete only in ht.c, and nothing is global.

## Build and test
    make                     # builds tests/test_ht, no warnings
    make test                # unit tests
    make memcheck            # rebuilds with -fsanitize=address,undefined and runs make test
    make clean               # removes everything the build made

## Tests
tests/test_ht.c prints PASS or FAIL per check, with what it got and what
it wanted, and a summary, and exits nonzero if any check fails, so make
test stops there. It checks (20 checks):

- ht_create(0) gives NULL
- an empty table (10 buckets): size 0, count of 5 is 0, longest chain 0
- one key added three times: count 3, size 1
- two keys in the same bucket (5 and 15 with 10 buckets): each counted
  1, and 25, never added, counted 0
- 1 to 1000 each counted once, size 1000
- the four rows of Table 2 (below)
- NULL for every function: ht_add gives -1, the others 0, and
  ht_destroy(NULL) does nothing
- destroying full tables: make memcheck reports no leaks

## The longest chain

| Keys added             | Buckets | Longest chain |
|------------------------|---------|---------------|
| 1, 2, 3, ..., 1000     | 10      | 100           |
| 1, 2, 3, ..., 1000     | 1000    | 1             |
| 10, 20, 30, ..., 10000 | 1000    | 10            |
| 10, 20, 30, ..., 10000 | 1009    | 1             |

Row 3 gives 10 and not 1 because every key and 1000 are multiples of 10.
If you divide a multiple of 10 by another multiple of 10, the remainder is also gonna be a multiple of 10, and all 1000 keys land in only 100 of the 1000 buckets (0, 10...990), 10 to each. 1009 is prime, so it shares no factor with 10, and the remainders of the keys spread over the buckets instead of repeating, so each key gets its own.
