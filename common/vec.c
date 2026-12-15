#include "common/vec.h"
#include <stdlib.h>
#include <string.h>

struct vec* vec_new(size_t sz) {
    struct vec* v = malloc(sizeof(struct vec));
    v->sz = sz;
    v->data = calloc(1, sizeof(void*) * sz);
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
    return v->data[i];
}

void vec_set(struct vec* v, size_t i, void* d) {
    free(v->data[i]);
    v->data[i] = d;
}

void vec_put(struct vec* v, void* d) {
    size_t new_sz = v->sz + 1;
    v->data = realloc(v->data, sizeof(void*) * new_sz);
    v->data[v->sz] = d;
    v->sz = new_sz;
}

void** vec_array(struct vec* v) {
    void** arr = malloc(sizeof(void*) * v->sz);
    memcpy(arr, v->data, sizeof(void*) * v->sz);
    return arr;
}