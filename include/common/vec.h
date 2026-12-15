#ifndef VEC_H
#define VEC_H

#include <stddef.h>

struct vec {
    size_t sz;
    size_t cap;
    void** data;
};

struct vec* vec_new(size_t sz);
void vec_shallow_free(struct vec* v);
void vec_free(struct vec* v);
void* vec_get(struct vec* v, size_t i);
void vec_set(struct vec* v, size_t i, void* d);
void vec_put(struct vec* v, void* d);
void** vec_array(struct vec* v);

#endif