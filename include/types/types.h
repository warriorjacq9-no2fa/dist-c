#ifndef TYPES_H
#define TYPES_H

#include <stddef.h>

enum kind {
    K_PRIMITIVE,
    K_POINTER,
    K_ARRAY,
    K_UNION,
    K_STRUCT,
    K_ENUM,
    K_FUNC,
    K_METHOD,
    K_INTERFACE
};

struct generic_param {
    char* name;
    struct type* constraint;
};

struct generic_arg {
    struct type* arg;
};

struct generic_info {
    size_t n_params;
    struct generic_arg** params;

    size_t n_args;
    struct generic_arg** args;
};

struct type {
    enum kind kind;
    char* name;
    struct generic_info* g;
    union {
        struct {
            size_t sz;
        } primitive;
        struct {
            struct type* stored;
        } pointer;
        struct {
            size_t len;
            struct type* stored;
        } array;
        struct {
            struct type** members;
        } k_union;
        struct {
            struct type** members;
        } k_struct;
        struct {
            struct type** members;
        } k_enum;
        struct {
            struct type* ret;
            size_t n_args;
            struct type** args;
        } func;
        struct {
            struct type* parent;
            struct type* ret;
            size_t n_args;
            struct type** args;
        } method;
        struct {
            struct type** members;
        } interface;
    };
};

#endif