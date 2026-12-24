#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "common/dict.h"
#include "common/util.h"

struct dict* dict_new(size_t sz) {
    struct dict* dict = xcalloc(1, sizeof(struct dict) + sz * sizeof(size_t));
    dict->k = xcalloc(1, sizeof(struct array) + sz * sizeof(void*));
    dict->v = xcalloc(1, sizeof(struct array) + sz * sizeof(void*));
    dict->sz = sz;
    return dict;
}

void dict_free(struct dict* dict) {
    if(dict == NULL) return;
    for(size_t i = 0; i < dict->sz; i++) free(dict->k->data[i]);
    for(size_t i = 0; i < dict->sz; i++) free(dict->v->data[i]);

    free(dict->k);
    free(dict->v);
    free(dict);
}

void dict_shallow_free(struct dict* dict) {
    if(dict == NULL) return;
    free(dict->k);
    free(dict->v);
    free(dict);
}

/* Append src onto dict and destroy src */
struct dict* dict_append(struct dict* dest, struct dict* src) {
    dest = xrealloc(dest, sizeof(struct dict) + (dest->sz + src->sz) * sizeof(size_t));

    size_t sz = sizeof(struct array) + (dest->sz + src->sz) * sizeof(void*);

    dest->k = xrealloc(dest->k, sz);
    dest->v = xrealloc(dest->v, sz);

    if(src->sz > 0) {
        memcpy(&dest->k->data[dest->sz], src->k->data, src->sz * sizeof(void*));
        memcpy(&dest->v->data[dest->sz], src->v->data, src->sz * sizeof(void*));
        memcpy(&dest->len[dest->sz], src->len, src->sz * sizeof(size_t));

        dest->sz += src->sz;
    }

    free(src->k);
    free(src->v);
    free(src);
    return dest;
}

void* dict_get(struct dict* dict, void* key, size_t key_len) {
    for(size_t i = 0; i < dict->sz; i++) {
        if(dict->len[i] != key_len) continue;
        if(memcmp(dict->k->data[i], key, dict->len[i]) == 0)
            return dict->v->data[i];
    }
    return NULL;
}