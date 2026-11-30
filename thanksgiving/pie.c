// pie.c - ECE 361 Thanksgiving contest: who gets the last slice of pie?
//
// The guests sit in a ring, in the order they appear in the input file.
// Starting from the first guest, we count k guests around the ring; the
// k-th guest leaves for the couch. Counting starts again from the guest
// after them, and so on, until one guest is left: they get the last slice.
// (This is the Josephus problem.)
//
// Two ways to seat the guests, chosen by k (see main at the bottom):
//
//   k <= CUTOFF: a singly linked circle (struct guest). The leanest choice:
//       one pointer per guest. Each round walks (k - 1) % m guests, so it is
//       fast for small k, but for large k it can walk the whole table for
//       every single guest who leaves.
//
//   k > CUTOFF: a balanced binary tree (struct node) with the guests in
//       seating order from left to right. Every node remembers how many
//       guests are still seated in its LEFT subtree, so "the r-th guest
//       still seated" is a walk of about 20 steps down from the root,
//       whatever k is. To hide the time spent waiting on memory, 4 guests'
//       walks go down the tree at the same time.
//
// CUTOFF = 12 is where the two take the same CPU time on 1,000,000 guests:
// below it the circle is faster, above it the tree is.
//
// Both modes read their input and write their output through their own
// 64 KB buffers (struct reader, struct writer), which is faster than fgets
// and printf.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define K_MAX 2000000000LL   // the largest k the contest allows
#define CUTOFF 12            // k <= CUTOFF: circle, k > CUTOFF: tree

// Reads k from the command line: digits only, from 1 to K_MAX.
// Returns 0 and stores k on success, -1 for anything else ("", "0", "-3",
// "12abc", or a number too big), so main can print the usage line.
static int parse_k(const char *s, long long *k) {
    if (s[0] == '\0') {
        return -1;
    }
    long long value = 0;
    for (int i = 0; s[i] != '\0'; i ++) {
        if (s[i] < '0' || s[i] > '9') {
            return -1;
        }
        value = value * 10 + (s[i] - '0');
        if (value > K_MAX) {          // stop before value can overflow
            return -1;
        }
    }
    if (value == 0) {
        return -1;
    }

    *k = value;
    return 0;
}

// ---------------------------------------------------------------------------
// Fast input and output (used by both modes)
// ---------------------------------------------------------------------------
// fgets + strlen look at every byte of a line twice, and printf reads its
// "%s" format again for every guest. Instead, the input is read 64 KB at a
// time and each '\n' is found with memchr, and the output is collected in
// our own 64 KB buffer that goes out with one fwrite whenever it is full.

// The input buffer: buf[pos .. end) has been read but not used yet.
struct reader {
    char buf[1 << 16];
    size_t pos, end;
    int eof;              // 1 once fread has reached the end of the input
};

// Points *line at the next line (without its '\n') and sets *len.
// Returns 1, or 0 when there are no lines left. *line points into the
// buffer, so it is only good until the next call: the caller copies it.
static int next_line(struct reader *rd, char **line, size_t *len) {
    for (;;) {
        char *start = rd->buf + rd->pos;
        char *nl = memchr(start, '\n', rd->end - rd->pos);
        if (nl != NULL) {                    // a whole line is in the buffer
            *line = start;
            *len = (size_t)(nl - start);
            rd->pos = (size_t)(nl - rd->buf) + 1;
            return 1;
        }
        if (rd->eof) {
            if (rd->pos == rd->end) {        // nothing left at all
                return 0;
            }
            *line = start;                   // the last line had no '\n'
            *len = rd->end - rd->pos;
            rd->pos = rd->end;
            return 1;
        }
        // Only part of a line is left: move it to the front of the buffer
        // and read more behind it. A name is at most 40 characters (160
        // bytes in UTF-8), so a whole line always fits.
        size_t rest = rd->end - rd->pos;
        memmove(rd->buf, start, rest);
        rd->pos = 0;
        rd->end = rest;
        size_t got = fread(rd->buf + rest, 1, sizeof rd->buf - rest, stdin);
        rd->end += got;
        if (got == 0) {
            rd->eof = 1;
        }
    }
}

// The output buffer: buf[0 .. len) is waiting to be written.
struct writer {
    char buf[1 << 16];
    size_t len;
};

// Adds n bytes to the output, writing the buffer out first if they don't fit.
static void put(struct writer *w, const char *s, size_t n) {
    if (w->len + n > sizeof w->buf) {
        fwrite(w->buf, 1, w->len, stdout);
        w->len = 0;
    }
    memcpy(w->buf + w->len, s, n);
    w->len += n;
}

// Adds one output line: the prefix ("couch: " or "last slice: ", plen
// bytes long), the name, and '\n'.
static void put_guest(struct writer *w, const char *prefix, size_t plen,
                      const char *name) {
    put(w, prefix, plen);
    put(w, name, strlen(name));
    put(w, "\n", 1);
}

// Writes out whatever is still in the buffer. Called once, at the end.
static void flush(struct writer *w) {
    fwrite(w->buf, 1, w->len, stdout);
    w->len = 0;
}

// ---------------------------------------------------------------------------
// The circle (used when k <= CUTOFF)
// ---------------------------------------------------------------------------

// One guest in the circle. The name is stored inside the node itself (a
// flexible array member), so each guest is exactly one malloc.
struct guest {
    struct guest *next;   // the guest sitting after me; the last guest points
                          // back to the first, which closes the circle
    char name[];
};

// Reads one name per line into a circle, in seating order.
// Returns the LAST guest (the one just before the first), or NULL if there
// are no guests. *count gets the number of guests.
static struct guest *read_guests(struct reader *rd, long long *count) {
    struct guest *head = NULL;
    struct guest *tail = NULL;
    *count = 0;

    char *line;
    size_t len;
    while (next_line(rd, &line, &len)) {
        // next_line already dropped the '\n'; a Windows editor also
        // leaves a '\r' before it
        while (len > 0 && line[len-1] == '\r') {
            len--;
        }
        if (len == 0) {               // empty lines are skipped
            continue;
        }
        // one malloc: the node plus room for the name and its '\0'
        struct guest *g = malloc(sizeof *g + len + 1);
        if (g == NULL) {
            return NULL;
        }
        memcpy(g->name, line, len);
        g->name[len] = '\0';
        if (head == NULL) {           // first guest: a circle of one
            head = tail = g;
            g->next = g;
        }
        else {                        // append after tail, point back to head
            tail->next = g;
            g->next = head;
            tail = g;
        }
        (*count)++;
    }

    return tail;
}

// Plays the whole game on the circle.
static void run_circle(long long k) {
    struct reader rd;             // 64 KB input buffer, on the stack
    struct writer out;            // 64 KB output buffer, on the stack
    rd.pos = 0;
    rd.end = 0;
    rd.eof = 0;
    out.len = 0;

    long long n;
    struct guest *last = read_guests(&rd, &n);

    if (last == NULL) {
        printf("no guests: more pie for the cook\n");
        return;
    }

    // "before" is the guest just BEFORE the one we start counting from.
    // A singly linked list can only unlink a node from the node before it,
    // so we always stand one guest behind. At the start that is the last
    // guest, because counting starts at the first.
    struct guest *before = last;
    long long m = n;                  // guests still seated

    while (m > 1) {
        // Counting k guests means moving k - 1 times. Every whole lap of m
        // guests ends where it started, so % m skips all the full laps:
        // with k = 2,000,000,000 this is the difference between hours and
        // nothing.
        long long steps = (k - 1) % m;

        for (long long i = 0; i < steps; i ++) {
            before = before->next;
        }

        // the guest after "before" leaves: unlink them and free them now
        struct guest *leaving = before->next;
        before->next = leaving->next;
        put_guest(&out, "couch: ", 7, leaving->name);
        free(leaving);
        m--;
        // "before" stays where it is: the next count starts at the guest
        // after the one who just left, which is before->next again
    }

    put_guest(&out, "last slice: ", 12, before->name);
    flush(&out);                  // write out what is still in the buffer
    free(before);

    return;
}

// ---------------------------------------------------------------------------
// The tree (used when k > CUTOFF)
// ---------------------------------------------------------------------------

// One guest in the tree. Reading the tree from left to right (in-order)
// gives the guests in seating order. Guests who leave stay in the tree
// with seated = 0: removing nodes would mean rebalancing, and a node that
// is still holding up the tree cannot be freed yet anyway. They are all
// freed at the end.
struct node {
    struct node *leftChild;    // guests seated before me (in my subtree)
    struct node *rightChild;   // guests seated after me (in my subtree)
                               // while reading, rightChild is borrowed as
                               // "next" to keep the guests in a plain list

    uint32_t leftSeated;       // how many guests in my LEFT subtree are
                               // still seated
    unsigned char seated;      // 1 while my own guest is still at the table
    char name[];
};

// Reads one name per line straight into tree nodes (one malloc per guest),
// linked in seating order through rightChild as a plain list that ends in
// NULL. build_tree turns that list into the tree. Returns the first guest,
// or NULL if there are none. *count gets the number of guests.
static struct node *read_nodes(struct reader *rd, long long *count) {
    struct node *head = NULL;
    struct node *tail = NULL;
    *count = 0;
    char *line;
    size_t len;
    while (next_line(rd, &line, &len)) {
        while (len > 0 && line[len-1] == '\r') {
            len--;
        }
        if (len == 0) {
            continue;
        }
        struct node *nd = malloc(sizeof *nd + len + 1);
        if (nd == NULL) {
            return NULL;
        }
        memcpy(nd->name, line, len);
        nd->name[len] = '\0';
        nd->leftChild = NULL;
        nd->rightChild = NULL;        // the end of the list, for now
        nd->leftSeated = 0;
        nd->seated = 1;               // everyone starts at the table
        if (head == NULL) {
            head = tail = nd;
        }
        else {
            tail->rightChild = nd;
            tail = nd;
        }
        (*count)++;
    }

    return head;
}

// Turns the next n guests of the list at *cursor into a balanced tree and
// returns its root. It builds in seating order: first the left half, then
// the middle guest as the root, then the right half, taking each guest off
// the front of the list as it goes. Every guest is visited once: O(n), no
// extra mallocs. The tree is about log2(n) deep: 20 levels for 1,000,000.
static struct node *build_tree(struct node **cursor, long long n) {
    if (n == 0) {
        return NULL;
    }

    struct node *left = build_tree(cursor, n / 2);   // the first n/2 guests
    struct node *root = *cursor;                     // the next guest
    *cursor = root->rightChild;    // move along the list BEFORE rightChild
                                   // is overwritten on the next line
    root->leftChild = left;
    root->rightChild = build_tree(cursor, n - n / 2 - 1);   // the rest
    root->seated = 1;
    root->leftSeated = n / 2;      // everyone on the left is still seated

    return root;
}

// Moves one walk down ONE level of the tree.
//   *t: the node this walk is standing on
//   *r: which guest the walk is looking for, counted from 0 among the
//       guests still seated in *t's subtree
// Returns 0 when *t is the guest who leaves (and marks them gone).
// Returns 1 after moving *t one level down (*r is updated to count inside
// the new, smaller subtree).
// It only ever reads the node it is standing on, so each level costs one
// trip to memory.
static int step(struct node **t, uint32_t *r) {
    struct node *x = *t;
    uint32_t ls = x->leftSeated;
    uint32_t se = x->seated;

    // Inside x's subtree the seated guests, in order, are: the ls guests on
    // the left (numbers 0 .. ls-1), then x itself if seated (number ls),
    // then the guests on the right.
    if (*r == ls && se == 1) {
        x->seated = 0;                // found: this guest goes to the couch
        return 0;
    }

    if (*r < ls) {
        // the guest is on my left, and they are about to leave:
        // one fewer guest seated on my left
        x->leftSeated = ls - 1;
        x = x->leftChild;
    }
    else {
        // the guest is on my right: skip my whole left side and me, and
        // count from 0 again inside the right subtree. Nothing to update
        // here, because this node only keeps a count of its LEFT side.
        *r -= ls + se;
        x = x->rightChild;
    }

    // We don't know yet which way the walk will go from x, so ask the CPU
    // to start loading both of x's children now. By the time this walk's
    // next step runs, the one it needs is (hopefully) already in the cache.
    // Prefetching a NULL child is harmless: a prefetch is only a hint.
    __builtin_prefetch(x->leftChild);
    __builtin_prefetch(x->rightChild);

    *t = x;
    return 1;
}

// Works out the rank of the next guest to leave, counted from 0 among the
// guests still seated, the same way the circle does.
//   *pos: the rank of the previous guest who left (starts at 0)
//   *m:   how many guests are still seated
// After a guest leaves at rank pos, the guest after them slides into rank
// pos, so counting k guests from there lands on pos + k - 1, and % m skips
// the whole laps. This only uses pos, m and k, and never looks at the tree,
// which is why run_tree can work out 4 ranks before any walk has started.
static uint32_t next_rank(long long *pos, long long *m, long long k) {
    if (*m > 1) {
        *pos = (*pos + k - 1) % *m;
        (*m)--;
    }
    else {
        *pos = 0;     // one guest left: the last slice is rank 0
    }
    return (uint32_t)*pos;
}

// Prints one guest in leaving order, into the output buffer w.
//   *left: how many guests have not been printed yet
// The very last guest printed gets the last slice; everyone else the couch.
static void say(struct writer *w, struct node *g, long long *left) {
    (*left)--;
    if (*left == 0) {
        put_guest(w, "last slice: ", 12, g->name);
    }
    else {
        put_guest(w, "couch: ", 7, g->name);
    }
}

// Frees every node, children first. Post-order matters: after free(t) we
// could no longer read t->leftChild and t->rightChild to find the rest.
static void free_tree(struct node *t) {
    if (t == NULL) {
        return;
    }
    free_tree(t->leftChild);
    free_tree(t->rightChild);
    free(t);
}

// Plays the whole game on the tree, 4 guests at a time.
//
// Why 4 at a time? One walk is about 20 levels, and the deep levels are
// usually not in the cache, so the CPU spends most of a walk waiting for
// memory, one level after another. 4 independent walks can wait at the
// same time, so the waits overlap instead of adding up.
//
// Why is that still correct? Walk 1 is looking for its guest in the table
// AFTER walk 0's guest has left. Every walk moves exactly one level per
// round, so all 4 are always at the same depth, and in each round they
// step in age order: w0, then w1, then w2, then w3. So whenever two walks
// pass through the same node, the older one updates leftSeated / seated
// first, and the younger one sees the table as if the older guest had
// already gone.
//
// Why print at the end of the round? A younger walk can find its guest
// higher up the tree and finish first, but the output has to be in
// leaving order: t0, t1, t2, t3.
static void run_tree(long long k) {
    struct reader rd;             // 64 KB input buffer, on the stack
    struct writer out;            // 64 KB output buffer, on the stack
    rd.pos = 0;
    rd.end = 0;
    rd.eof = 0;
    out.len = 0;

    long long n;
    struct node *list = read_nodes(&rd, &n);
    if (list == NULL) {
        printf("no guests: more pie for the cook\n");
        return;
    }
    struct node *root = build_tree(&list, n);
    long long pos = 0;   // rank of the last guest who left (see next_rank)
    long long m = n;     // guests still seated (see next_rank)
    long long left = n;  // guests not printed yet (see say)
    while (left > 0) {
        long long g = left < 4 ? left : 4;   // guests this round: 4, except
                                             // at the very end

        // 4 walks, all starting at the root. t = where the walk is,
        // r = which seated guest it is looking for, w = 1 while it is
        // still walking. Named variables instead of an array, because the
        // rules allow no array that holds the guests.
        struct node *t0 = root, *t1 = root, *t2 = root, *t3 = root;
        uint32_t r0 = 0, r1 = 0, r2 = 0, r3 = 0;
        int w0 = 0, w1 = 0, w2 = 0, w3 = 0;

        // the next g ranks, in leaving order (no tree needed for this)
        r0 = next_rank(&pos, &m, k);
        w0 = 1;
        if (g > 1) {
            r1 = next_rank(&pos, &m, k);
            w1 = 1;
        }
        if (g > 2) {
            r2 = next_rank(&pos, &m, k);
            w2 = 1;
        }
        if (g > 3) {
            r3 = next_rank(&pos, &m, k);
            w3 = 1;
        }

        // one level per walk per round, oldest walk first (see above)
        while (w0 || w1 || w2 || w3) {
            if (w0) {
                w0 = step(&t0, &r0);
            }
            if (w1) {
                w1 = step(&t1, &r1);
            }
            if (w2) {
                w2 = step(&t2, &r2);
            }
            if (w3) {
                w3 = step(&t3, &r3);
            }
        }

        // every walk now stands on its guest: print them in leaving order
        say(&out, t0, &left);
        if (g > 1) {
            say(&out, t1, &left);
        }
        if (g > 2) {
            say(&out, t2, &left);
        }
        if (g > 3) {
            say(&out, t3, &left);
        }
    }

    flush(&out);                  // write out what is still in the buffer
    free_tree(root);
}

int main(int argc, char *argv[]) {
    long long k;

    if (argc != 2 || parse_k(argv[1], &k) != 0) {
        fprintf(stderr, "usage: ./pie k (k >= 1)\n");
        return 1;
    }
    if (k <= CUTOFF) {
        run_circle(k);    // small k: short walks, least memory
    }
    else {
        run_tree(k);      // large k: about 20 steps per guest, any k
    }
    return 0;
}
