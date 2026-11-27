#include <stdio.h>
#include "ht.h"

static int total = 0;
static int failures = 0;


/* size_t check: passes if got equals want; counts the check either way */
static void check_size(const char *name, size_t got, size_t want) {
    total++;
    if (got == want) {
        printf("PASS %-50s got: %5zu, want: %5zu\n", name, got, want);
    }
    else {
        printf("FAIL %-50s got: %5zu, want: %5zu\n", name, got, want);
        failures++;
    }
}

/* Integer check: passes if got equals want; counts the check either way */
static void check_int(const char *name, int got, int want) {
    total++;
    if (got == want) {
        printf("PASS %-50s got: %5d, want: %5d\n", name, got, want);
    }
    else {
        printf("FAIL %-50s got: %5d, want: %5d\n", name, got, want);
        failures++;
    }
}
static void addKeys(ht_t *t, int start, int end, size_t inc) {
    for (int k = start; k < end + 1; k += inc) {
        ht_add(t, k);
    }
}


int main(void) {

    check_int("ht_create(0) is NULL", ht_create(0) == NULL, 1);

    ht_t *t = ht_create(10);
    check_int("create 10 is not NULL", t != NULL, 1);
    check_size("empty: ht_size(t) = 0", ht_size(t), 0);
    check_size("empty: ht_count(t, 5) = 0", ht_count(t, 5), 0);
    check_size("empty: ht_longest_chain(t) = 0", ht_longest_chain(t), 0);
    ht_destroy(t);

    t = ht_create(10);
    for (int i = 0; i < 3; i ++) {
        ht_add(t, 5);
    }
    check_size("added 5 three times: ht_size(t) = 1", ht_size(t), 1);
    check_size("added 5 three times: ht_count(t, 5) = 3", ht_count(t, 5), 3);
    ht_destroy(t);

    t = ht_create(10);
    ht_add(t, 5);
    ht_add(t, 15);
    check_int("same bucket: ht_count(t, 5)  = 1", ht_count(t, 5), 1);
    check_int("same bucket: ht_count(t, 15) = 1", ht_count(t, 15), 1);
    check_int("same bucket: ht_count(t, 25) = 0", ht_count(t, 25), 0);
    ht_destroy(t);

    t = ht_create(10);
    addKeys(t, 1, 1000, 1);
    size_t wrong = 0;
    for (int k = 1; k < 1001; k ++) {
        if (ht_count(t, k) != 1) {
            wrong ++;
        }
    }
    check_size("1-1000: 10 buckets: keys not counted once", wrong, 0);
    check_size("1-1000: 10 buckets: ht_size(t) = 1000", ht_size(t), 1000);
    check_size("1-1000: 10 buckets: ht_longest_chain(t) = 100", ht_longest_chain(t), 100);
    ht_destroy(t);

    t = ht_create(1000);
    addKeys(t, 1, 1000, 1);
    check_size("1-1000: 1000 buckets: ht_longest_chain(t) = 1", ht_longest_chain(t), 1);
    ht_destroy(t);

    t = ht_create(1000);
    addKeys(t, 10, 10000, 10);
    check_size("10-10000: 1000 buckets: ht_longest_chain(t) = 10", ht_longest_chain(t), 10);
    ht_destroy(t);

    t = ht_create(1009);
    addKeys(t, 10, 10000, 10);
    check_size("10-10000: 1009 buckets: ht_longest_chain(t) = 1", ht_longest_chain(t), 1);
    ht_destroy(t);

    check_int("NULL check: ht_add(NULL,5)", ht_add(NULL, 5), -1);
    check_size("NULL check: ht_count(NULL,5)", ht_count(NULL, 5), 0);
    check_size("NULL check: ht_size(NULL)", ht_size(NULL), 0);
    check_size("NULL check: ht_longest_chain(NULL)", ht_longest_chain(NULL), 0);
    ht_destroy(NULL);

    printf("%d/%d passed\n", total - failures, total);
    return failures != 0;
}



