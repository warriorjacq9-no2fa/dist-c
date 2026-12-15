#include <stdlib.h>
#include <string.h>
#include "symbols/types.h"
#include "common/util.h"

// TODO: get_type
struct type* get_type(struct ast* ast) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_FUNC_PROTO: {
            struct func_type* t = xmalloc(sizeof(struct func_type));
            t->base.kind = KIND_FUNC;
            t->ret = get_type(ast->ternary.left->binary.left);

            struct ast* args = ast->ternary.center;
            t->args_len = args->list.sz;
            t->args = xmalloc(sizeof(struct type*) * t->args_len);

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

void free_type(struct type* type) {
    if(type == NULL) return;
    switch(type->kind) {
        case KIND_INT:
        case KIND_FLOAT:
            break;
        case KIND_POINTER: {
            struct pointer_type* t = (struct pointer_type*) type;
            free_type(t->stored);
            break;
        }
        case KIND_ARRAY: {
            struct array_type* t = (struct array_type*) type;
            free_type(t->stored);
            break;
        }
        case KIND_FUNC: {
            struct func_type* t = (struct func_type*) type;
            for(size_t i = 0; i < t->args_len; i++) free_type(t->args[i]);
            free(t->args);
            free_type(t->ret);
            break;
        }
    }
    free(type);
}