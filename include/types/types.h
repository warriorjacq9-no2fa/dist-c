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

enum primitive_kind {
    PRIM_VOID, PRIM_BOOL,
    PRIM_CHAR, PRIM_SCHAR, PRIM_UCHAR,
    PRIM_SHORT, PRIM_USHORT, PRIM_INT, PRIM_UINT,
    PRIM_LONG, PRIM_ULONG, PRIM_LLONG, PRIM_ULLONG,
    PRIM_FLOAT, PRIM_DOUBLE, PRIM_LDOUBLE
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
    char* name;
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
    bool is_variadic;
};

struct enumerator {
    char* name;
    int value;
};

struct enum_type {
    struct type* underlying;
    size_t n_vals;
    struct enumerator* vals;
};

struct type {
    enum type_kind kind;
    bool is_complete;
    size_t size, align;
    union {
        enum primitive_kind prim;
        struct type_use pointee;
        struct array_type array;
        struct aggregate_type agg;
        struct func_type func;
        struct enum_type t_enum;
    };
};

#endif