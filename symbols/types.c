#include "symbols/types.h"
#include <stdlib.h>
#include <string.h>

// TODO: get_type
struct type* get_type(struct ast* ast) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_FUNC_PROTO: {
            struct func_type* t = malloc(sizeof(struct func_type));
            t->base.kind = KIND_FUNC;
            t->ret = get_type(ast->ternary.left->binary.left);

            struct ast* args = ast->ternary.center;
            t->args_len = args->list.sz;
            t->args = malloc(sizeof(struct type*) * t->args_len);

            for(size_t i = 0; i < args->list.sz; i++)
                t->args[i] = get_type(args->list.list[i]->ternary.left);
            return (struct type*)t;
        }
        case OP_VAR_PROTO: {
            struct ast* type = ast->binary.left->binary.left;
        }
        case OP_TYPE: {
        }
        default: return NULL;
    }
}