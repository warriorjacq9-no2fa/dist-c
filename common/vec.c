#include <stdlib.h>
#include <string.h>
#include "common/vec.h"
#include "common/util.h"

struct vec* vec_new(size_t sz) {
    struct vec* v = xmalloc(sizeof(struct vec));
    v->sz = sz;
    v->cap = (sz <= 8) ? 8 : (1U << (32 - __builtin_clz(sz - 1)));
    v->data = xcalloc(1, sizeof(void*) * v->cap);
    return v;
}

void vec_shallow_free(struct vec* v) {
    free(v->data);
    free(v);
}

void vec_free(struct vec* v) {
    for(size_t i = 0; i < v->sz; i++)
        free(v->data[i]);
    vec_shallow_free(v);
}

void* vec_get(struct vec* v, size_t i) {
    if(i >= v->sz) return NULL;
    return v->data[i];
}

void vec_set(struct vec* v, size_t i, void* d) {
    if(i >= v->sz) return;
    v->data[i] = d;
}

void vec_put(struct vec* v, void* d) {
    if(v->sz >= v->cap) {
        v->cap *= 2;
        v->data = xrealloc(v->data, sizeof(void*) * v->cap);
    }
    v->data[v->sz++] = d;
}

void** vec_array(struct vec* v) {
    void** arr = xmalloc(sizeof(void*) * v->sz);
    memcpy(arr, v->data, sizeof(void*) * v->sz);
    return arr;
}