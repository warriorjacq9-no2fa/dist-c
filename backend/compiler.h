#ifndef COMPILER_H
#define COMPILER_H

#include "../frontend/ast.h"

#define BUFFER_SZ 1048576

struct compiler {
    struct ast* ast;
    struct dict* vars, *stack_vars, *args;
    size_t buf_idx;
    char buffer[BUFFER_SZ];
};

void compile(struct compiler* c, struct ast* ast);

#endif