#ifndef DICT_H
#define DICT_H

#include <stddef.h>

struct array {
    void* data[];
};

struct dict {
    size_t sz;
    struct array* k;
    struct array* v;
    size_t len[];
};

struct dict* dict_new(size_t sz);
void dict_free(struct dict* dict);
void dict_shallow_free(struct dict* dict);
struct dict* dict_append(struct dict* dest, struct dict* src);
void* dict_get(struct dict* dict, void* key, size_t key_len);
void dict_print(struct dict* dict);

#endif