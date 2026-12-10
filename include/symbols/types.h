#ifndef TYPES_H
#define TYPES_H

#include "common/ast.h"
#include <stddef.h>
#include <stdbool.h>

struct type {
    enum kind {
        KIND_INT,
        KIND_FLOAT,
        KIND_POINTER,
        KIND_ARRAY,
        KIND_FUNC
    } kind;
};

struct int_type {
    struct type base;

    size_t bytes;
    bool is_signed;
};

struct float_type {
    struct type base;

    size_t bytes;
};

struct pointer_type {
    struct type base;

    struct type* stored;
    size_t n_refs;
};

struct array_type {
    struct type base;

    struct type* stored;
    size_t n_dims;
};

struct func_type {
    struct type base;

    struct type* ret;
    struct type** args;
    size_t args_len;
};

struct type* get_type(struct ast* ast);
void free_type(struct type* type);

#endif