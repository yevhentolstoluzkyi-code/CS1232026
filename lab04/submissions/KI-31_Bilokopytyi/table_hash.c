#include "wordfreq.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define FNV_OFFSET 14695981039346656037ULL
#define FNV_PRIME 1099511628211ULL

struct node {
    struct entry e;
    uint64_t hash;
    size_t len;
    struct node *next;
};

struct table {
    struct node **buckets;
    size_t nbuckets;
    size_t n;
};

static uint64_t fnv1a(const char *p, size_t len)
{
    uint64_t h = FNV_OFFSET;

    for (size_t i = 0; i < len; i++) {
        h ^= (unsigned char)p[i];
        h *= FNV_PRIME;
    }

    return h;
}

struct table *table_new(void)
{
    struct table *t = malloc(sizeof(*t));

    if (t == NULL)
        return NULL;

    t->nbuckets = 1024;
    t->n = 0;
    t->buckets = calloc(t->nbuckets, sizeof(*t->buckets));

    if (t->buckets == NULL) {
        free(t);
        return NULL;
    }

    return t;
}

static int grow(struct table *t)
{
    if (t->nbuckets > SIZE_MAX / 2)
        return -1;

    size_t size = t->nbuckets * 2;
    struct node **b = calloc(size, sizeof(*b));

    if (b == NULL)
        return -1;

    for (size_t i = 0; i < t->nbuckets; i++) {
        struct node *p = t->buckets[i];

        while (p != NULL) {
            struct node *next = p->next;
            size_t j = p->hash & (size - 1);

            p->next = b[j];
            b[j] = p;
            p = next;
        }
    }

    free(t->buckets);
    t->buckets = b;
    t->nbuckets = size;

    return 0;
}

int table_add(struct table *t, const char *word, size_t len)
{
    uint64_t h = fnv1a(word, len);
    size_t i = h & (t->nbuckets - 1);

    struct node *p = t->buckets[i];

    while (p != NULL) {
        if (p->hash == h && p->len == len &&
            memcmp(p->e.word, word, len) == 0) {
            p->e.count++;
            return 0;
        }

        p = p->next;
    }

    if (t->n >= t->nbuckets) {
        if (grow(t) != 0)
            return -1;

        i = h & (t->nbuckets - 1);
    }

    if (len == SIZE_MAX)
        return -1;

    p = malloc(sizeof(*p));

    if (p == NULL)
        return -1;

    p->e.word = malloc(len + 1);

    if (p->e.word == NULL) {
        free(p);
        return -1;
    }

    memcpy(p->e.word, word, len);
    p->e.word[len] = '\0';
    p->e.count = 1;
    p->hash = h;
    p->len = len;

    p->next = t->buckets[i];
    t->buckets[i] = p;
    t->n++;

    return 0;
}

size_t table_size(const struct table *t)
{
    return t->n;
}

struct entry **table_entries(const struct table *t)
{
    if (t->n > SIZE_MAX / sizeof(struct entry *))
        return NULL;

    struct entry **a = malloc(
        (t->n ? t->n : 1) * sizeof(*a)
    );

    if (a == NULL)
        return NULL;

    size_t k = 0;

    for (size_t i = 0; i < t->nbuckets; i++) {
        struct node *p = t->buckets[i];

        while (p != NULL) {
            a[k++] = &p->e;
            p = p->next;
        }
    }

    return a;
}

void table_free(struct table *t)
{
    if (t == NULL)
        return;

    for (size_t i = 0; i < t->nbuckets; i++) {
        struct node *p = t->buckets[i];

        while (p != NULL) {
            struct node *next = p->next;

            free(p->e.word);
            free(p);
            p = next;
        }
    }

    free(t->buckets);
    free(t);
}
