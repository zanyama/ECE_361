# AI usage

**Tool:** Claude Opus 5.5 (Claude Code)

**How I used it:** One step at a time, like HW7 and HW8. For each part
(ht.h, each function in ht.c, the tests) Claude explained anything I
didn't understand: what separate chaining is (with a picture of the
buckets for 12 5 22 5), why the bucket array is a struct node **, why
calloc makes every bucket NULL, why a half-built table is freed with
free and not ht_destroy, saving next before free, the order of the two
pointer assignments for inserting at the front, a node's count vs the
length of its chain, and what the sanitizer's leak report meant. It gave
hints and skeletons, and I wrote the code. After each step Claude
compiled it, ran small checks of its own (not submitted), and pointed out
bugs, which I fixed.

**What Claude wrote:**
- The empty Takes/Returns/Assumes comment template in ht.h (I filled in
  every comment)
- The `struct node **buckets` declaration and the calloc line in
  ht_create, and the step-by-step comment skeleton for ht_create that I
  filled in
- The comments in ht.c, which I then went through and revised
- A table to keep track of which tests to implement
- the two-loop "count the wrong ones" pattern
- The Makefile, adapted from my HW8 Makefile
- A draft of README.md, including the two sentences on Table 2, which I
  edited
- A draft of this file, which I edited

**What I wrote:** All the code in ht.h, ht.c and tests/test_ht.c except
what is listed above, including the structs, the size field in struct ht
so ht_size doesn't walk the chains, and the addKeys helper (my idea).

**One thing it got wrong:** The first command it gave me to compile the
tests by hand left out -I., so gcc couldn't find ht.h from tests/. It
explained why and corrected it.
