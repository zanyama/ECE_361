/* test_remove.c: unit tests for bst_remove (bonus). Prints PASS or FAIL
 * per check and a summary, and exits nonzero if any check fails. */
#include <stdio.h>
#include "bst.h"

static int total = 0;
static int failures = 0;

/* size_t check: passes if got equals want; counts the check either way */
static void check_size(const char *name, size_t got, size_t want) {
    total++;
    if (got == want) {
        printf("PASS %s\n", name);
    }
    else {
        printf("FAIL %s: got %zu, want %zu\n", name, got, want);
        failures++;
    }
}

/* int check: for bst_remove's 0 / -1 */
static void check_int(const char *name, int got, int want) {
    total++;
    if (got == want) {
        printf("PASS %s\n", name);
    }
    else {
        printf("FAIL %s: got %d, want %d\n", name, got, want);
        failures++;
    }
}

/* bool check: passes if got equals want; counts the check either way */
static void check_bool(const char *name, bool got, bool want) {
    total++;
    if (got == want) {
        printf("PASS %s\n", name);
    }
    else {
        printf("FAIL %s: got %s, want %s\n", name,
            got ? "true" : "false",
            want ? "true" : "false");
        failures++;
    }
}

int main(void) {
    size_t visits = 0;

    /* the original's seven keys, removing 10, 14, 27 as in BONUS.md */
    bst_t *tree = bst_create();
    int vals[7] = {27, 14, 35, 10, 19, 31, 42};
    for (int i = 0; i < 7; i ++) {
        bst_insert(tree, vals[i]);
    }

    // 10 is a leaf
    check_int("remove 10 (leaf): returns 0", bst_remove(tree, 10), 0);
    check_size("remove 10: size 6", bst_size(tree), 6);
    check_bool("remove 10: 10 gone", bst_contains(tree, 10, NULL), false);
    check_size("remove 10: height still 3", bst_height(tree), 3);

    // 14 now has one child, 19, which moves up under 27
    check_int("remove 14 (one child): returns 0", bst_remove(tree, 14), 0);
    check_size("remove 14: size 5", bst_size(tree), 5);
    check_bool("remove 14: 14 gone", bst_contains(tree, 14, NULL), false);
    check_bool("remove 14: 19 found", bst_contains(tree, 19, &visits), true);
    check_size("remove 14: 19 in 2 visits (27, 19)", visits, 2);

    // 27 is the root with two children: 31 takes its place
    check_int("remove 27 (two children): returns 0", bst_remove(tree, 27), 0);
    check_size("remove 27: size 4", bst_size(tree), 4);
    check_bool("remove 27: 27 gone", bst_contains(tree, 27, NULL), false);
    check_bool("remove 27: 31 found", bst_contains(tree, 31, &visits), true);
    check_size("remove 27: 31 is the root (1 visit)", visits, 1);
    check_bool("remove 27: 42 found", bst_contains(tree, 42, &visits), true);
    check_size("remove 27: 42 in 3 visits (31, 35, 42)", visits, 3);
    check_size("remove 27: height 3", bst_height(tree), 3);

    // a key that isn't there: -1, nothing changes
    check_int("remove 99 (missing): returns -1", bst_remove(tree, 99), -1);
    check_size("remove 99: size still 4", bst_size(tree), 4);

    // remove the rest, then the tree is empty
    bst_remove(tree, 31);
    bst_remove(tree, 19);
    bst_remove(tree, 35);
    bst_remove(tree, 42);
    check_size("remove all: size 0", bst_size(tree), 0);
    check_size("remove all: height 0", bst_height(tree), 0);
    check_int("remove from empty tree: returns -1", bst_remove(tree, 5), -1);
    check_int("insert after emptying: returns 0", bst_insert(tree, 5), 0);
    check_bool("insert after emptying: 5 found", bst_contains(tree, 5, NULL), true);
    bst_destroy(tree);

    /* NULL tree */
    check_int("remove from NULL: returns -1", bst_remove(NULL, 5), -1);

    /* duplicates: 50 30 70 30, the second 30 is the first 30's right child */
    bst_t *dupeTree = bst_create();
    bst_insert(dupeTree, 50);
    bst_insert(dupeTree, 30);
    bst_insert(dupeTree, 70);
    bst_insert(dupeTree, 30);
    check_int("dupes: remove 30 returns 0", bst_remove(dupeTree, 30), 0);
    check_size("dupes: size 3", bst_size(dupeTree), 3);
    check_bool("dupes: the other 30 is still there", bst_contains(dupeTree, 30, &visits), true);
    check_size("dupes: it moved up, 2 visits (50, 30)", visits, 2);
    check_int("dupes: remove 30 again returns 0", bst_remove(dupeTree, 30), 0);
    check_bool("dupes: no 30 left", bst_contains(dupeTree, 30, NULL), false);
    check_int("dupes: third remove returns -1", bst_remove(dupeTree, 30), -1);
    bst_destroy(dupeTree);

    /* two children where the smallest of the right subtree has a right child:
       50 30 70 60 65 -> removing 50 moves 60 up, and 65 takes 60's spot */
    bst_t *deepTree = bst_create();
    int deep[5] = {50, 30, 70, 60, 65};
    for (int i = 0; i < 5; i ++) {
        bst_insert(deepTree, deep[i]);
    }
    check_int("deep: remove 50 returns 0", bst_remove(deepTree, 50), 0);
    check_bool("deep: 60 found", bst_contains(deepTree, 60, &visits), true);
    check_size("deep: 60 is the root (1 visit)", visits, 1);
    check_bool("deep: 65 found", bst_contains(deepTree, 65, &visits), true);
    check_size("deep: 65 in 3 visits (60, 70, 65)", visits, 3);
    check_size("deep: size 4", bst_size(deepTree), 4);
    bst_destroy(deepTree);

    printf("%d/%d passed\n", total - failures, total);
    return failures == 0 ? 0 : 1;
}
