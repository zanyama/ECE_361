#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define K_MAX 2000000000LL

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
        if (value > K_MAX) {
            return -1;
        }
    }
    if (value == 0) {
        return -1;
    }

    *k = value;
    return 0;
}

struct guest {
    struct guest *next;
    char name[];
};


static struct guest *read_guests(long long *count) {
    char line[128];
    struct guest *head = NULL;
    struct guest *tail = NULL;
    *count = 0;

    while (fgets(line, sizeof line, stdin) != NULL) {
        size_t len = strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r')) {
            len--;
        }
        if (len == 0) {
            continue;
        }
        struct guest *g = malloc(sizeof *g + len + 1);
        if (g == NULL) {
            return NULL;
        }
        memcpy(g->name, line, len);
        g->name[len] = '\0';
        if (head == NULL) {
            head = tail = g;
            g->next = g;
        }
        else {
            tail->next = g;
            g->next = head;
            tail = g;
        }
        (*count)++;
    }
    return tail;
}

int main(int argc, char *argv[]) {
    long long k;

    if (argc != 2 || parse_k(argv[1], &k) != 0) {
        fprintf(stderr, "usage: ./pie k (k >= 1)\n");
        return 1;
    }

    long long n;
    struct guest *last = read_guests(&n);

    if (last == NULL) {
        printf("no guests: more pie for the cook\n");
        return 0;
    }

    struct guest *before = last;
    long long m = n;

    while (m > 1) {
        long long steps = (k - 1) % m;

        for (long long i = 0; i < steps; i ++) {
            before = before->next;
        }

        struct guest *leaving = before->next;
        before->next = leaving->next;
        printf("couch: %s\n", leaving->name);
        free(leaving);
        m--;
    }

    printf("last slice: %s\n", before->name);
    free(before);

    return 0;
}
