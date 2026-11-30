#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define K_MAX 2000000000LL
#define CUTOFF 30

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

struct node {
    struct node *leftChild;
    struct node *rightChild;
    uint32_t count;
    char name[];
};

static struct guest *read_guests(long long *count) {
    char line[256];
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

static struct node *read_nodes(long long *count) {
    char line[256];
    struct node *head = NULL;
    struct node *tail = NULL;
    *count = 0;
    while (fgets(line, sizeof line, stdin) != NULL) {
        size_t len = strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r')) {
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
        nd->rightChild = NULL;
        nd->count = 1;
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

static struct node *take_seat(struct node *t, uint32_t r) {
    while (1) {
        uint32_t lc = t->leftChild  ? t->leftChild->count  : 0;
        uint32_t rc = t->rightChild ? t->rightChild->count : 0;
        uint32_t self = t->count - lc - rc;
        if (t->leftChild) {
            __builtin_prefetch(t->leftChild->leftChild);
            __builtin_prefetch(t->leftChild->rightChild);
        }
        if (t->rightChild) {
            __builtin_prefetch(t->rightChild->leftChild);
            __builtin_prefetch(t->rightChild->rightChild);
        }

        t->count--;

        if (r < lc) {
            t = t->leftChild;
        }
        else if (r < lc + self) {
            return t;
        }
        else {
            r -= lc + self;
            t = t->rightChild;
        }

    }
}

static void free_tree(struct node *t) {
    if (t == NULL) {
        return;
    }
    free_tree(t->leftChild);
    free_tree(t->rightChild);
    free(t);
}

static struct node *build_tree(struct node **cursor, long long n) {
    if (n == 0) {
        return NULL;
    }

    struct node *left = build_tree(cursor, n / 2);
    struct node *root = *cursor;
    *cursor = root->rightChild;
    root->leftChild = left;
    root->rightChild = build_tree(cursor, n - n / 2 - 1);
    root->count = n;
    return root;
}

static void run_circle(long long k) {

    long long n;
    struct guest *last = read_guests(&n);

    if (last == NULL) {
        printf("no guests: more pie for the cook\n");
        return;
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

    return;
}

static void run_tree(long long k) {
    long long n;
    struct node *list = read_nodes(&n);
    if (list == NULL) {
        printf("no guests: more pie for the cook\n");
        return;
    }
    struct node *root = build_tree(&list, n);
    long long pos = 0;
    for (long long m = n; m > 1; m --) {
        pos = (pos + k - 1) % m;
        printf("couch: %s\n", take_seat(root, (uint32_t)pos)->name);
    }
    printf("last slice: %s\n", take_seat(root, 0)->name);

    free_tree(root);
}

int main(int argc, char *argv[]) {
    long long k;

    if (argc != 2 || parse_k(argv[1], &k) != 0) {
        fprintf(stderr, "usage: ./pie k (k >= 1)\n");
        return 1;
    }
    if (k <= CUTOFF) {
        run_circle(k);
    }
    else {
        run_tree(k);
    }
    return 0;
}
