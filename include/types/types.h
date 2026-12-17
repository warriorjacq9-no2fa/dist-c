#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stddef.h>

enum type_kind {
    TYPE_PRIMITIVE,
    TYPE_POINTER,
    TYPE_ARRAY,
    TYPE_UNION,
    TYPE_STRUCT,
    TYPE_ENUM,
    TYPE_FUNC,
    TYPE_INTERFACE
};

enum type_qualifiers {
    TQ_CONST = 1 << 0,
    TQ_VOLATILE = 1 << 1,
    TQ_RESTRICT = 1 << 2,
    TQ_ATOMIC = 1 << 3,
};

struct type_use {
    unsigned quals;
    struct type* type;
};

struct type_member {
    char* name;
    struct type_use type;
};

struct aggregate_type {
    size_t n_members;
    struct type_member* members;
};

enum array_kind {
    AK_CONSTANT,
    AK_INCOMPLETE,
    AK_VARIABLE
};

struct array_type {
    enum array_kind k;
    size_t len;
    struct type_use elem;
};

struct func_type {
    struct type_use ret;
    size_t n_args;
    struct type_use* args;
};

struct enumerator {
    char* name;
    int value;
};

struct enum_type {
    struct type* type;
    size_t n_vals;
    struct enumerator* vals;
};

struct type {
    enum type_kind kind;
    union {
        struct {
            size_t size;
        } primitive;
        struct {
            struct type_use stored;
        } pointer;
        struct array_type array;
        struct aggregate_type agg;
        struct func_type func;
        struct enum_type t_enum;
    };
};

#endif