#ifndef SCOPE_H
#define SCOPE_H

#include "common/ast.h"
#include "common/dict.h"
#include "symbols/types.h"
#include <stddef.h>

struct scope {
    struct scope* parent;
    struct dict* /* char*: struct symbol* */ symbols;
};

struct symbol {
    struct type* type;
    enum storage {
        S_GLOBAL,
        S_STACK,
        S_ARG
    } storage;
    union storage_id {
        struct global { char* label; } global;
        struct stack { size_t off; } stack;
        struct arg { size_t idx; } arg;
    } s_id;
};

struct scope* get_symbols(struct ast* ast, struct scope* parent);
struct symbol* lookup_symbol(struct scope* s, char* name);

#endif