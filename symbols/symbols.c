#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "symbols/symbols.h"
#include "symbols/types.h"
#include "common/dict.h"
#include "common/util.h"

struct symbol* get_symbol(struct ast* ast, bool stack, size_t i) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_FUNC_PROTO: {
            struct symbol* s = xmalloc(sizeof(struct symbol));
            struct type* t = get_type(ast);
            s->type = t;
            s->storage = S_GLOBAL;
            s->s_id.global.label = strdup(ast->ternary.left->binary.right->ident.value);
            return s;
        }
        case OP_VAR_PROTO: {
            struct symbol* s = xmalloc(sizeof(struct symbol));
            struct type* t = get_type(ast);
            s->type = t;
            if(stack) {
                s->storage = S_STACK;
                s->s_id.stack.off = i;
            } else {
                s->storage = S_GLOBAL;
                s->s_id.global.label = strdup(ast->binary.left->binary.right->ident.value);
            }
            return s;
        }
        case OP_ARG: {
            struct symbol* s = xmalloc(sizeof(struct symbol));
            struct type* t = get_type(ast);
            s->type = t;
            s->storage = S_ARG;
            s->s_id.arg.idx = i;
            return s;
        }
        default: return NULL;
    }
}

char* get_name(struct ast* ast) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_FUNC_PROTO: {
            return strdup(ast->ternary.left->binary.right->ident.value);
        }
        case OP_VAR_PROTO: {
            return strdup(ast->binary.left->binary.right->ident.value);
        }
        case OP_ARG: {
            return strdup(ast->ternary.center->ident.value);
        }
        default: return NULL;
    }
}

/* Called on entering a new scope */
struct scope* get_symbols(struct ast* ast, struct scope* parent) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_PROGRAM: {
            struct scope* s = xmalloc(sizeof(struct scope));
            s->parent = parent;
            s->symbols = dict_new(ast->list.sz);
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct symbol* sym = get_symbol(ast->list.list[i], false, i);
                if(sym) {
                    char* k = get_name(ast->list.list[i]);
                    s->symbols->k->data[i] = k;
                    s->symbols->len[i] = strlen(k) + 1;
                    s->symbols->v->data[i] = sym;
                }
            }
            return s;
        }
        case OP_FUNC_PROTO: {
            struct scope* s = xmalloc(sizeof(struct scope));
            s->parent = parent;
            struct ast* args = ast->ternary.center;
            s->symbols = dict_new(args->list.sz);
            for(size_t i = 0; i < args->list.sz; i++) {
                struct symbol* sym = get_symbol(args->list.list[i], true, i);
                if(sym) {
                    char* k = get_name(args->list.list[i]);
                    s->symbols->k->data[i] = k;
                    s->symbols->len[i] = strlen(k) + 1;
                    s->symbols->v->data[i] = sym;
                }
            }
            return s;
        }
        case OP_FUNC_BODY:
        case OP_STMT_BODY:
        case OP_SWITCH_BODY: {
            struct scope* s = xmalloc(sizeof(struct scope));
            s->parent = parent;
            s->symbols = dict_new(0);
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct symbol* sym = get_symbol(ast->list.list[i], true, i);
                if(sym) {
                    struct dict* d = dict_new(1);
                    char* k = get_name(ast->list.list[i]);
                    d->k->data[0] = k;
                    d->len[0] = strlen(k) + 1;
                    d->v->data[0] = sym;
                    s->symbols = dict_append(s->symbols, d);
                }
            }
            if(s->symbols->sz == 0) {
                dict_free(s->symbols);
                free(s);
                return NULL;
            }
            else return s;
        }
        
        case OP_FOR: {
            struct ast* decl = ast->binary.left->ternary.left;
            struct symbol* sym = get_symbol(decl, true, 0);
            if(sym) {
                struct scope* s = xmalloc(sizeof(struct scope));
                s->parent = parent;
                s->symbols = dict_new(1);
                char* k = get_name(decl);
                s->symbols->k->data[0] = k;
                s->symbols->len[0] = strlen(k) + 1;
                s->symbols->v->data[0] = sym;
                return s;
            } else return NULL;
        }

        default: return NULL;
    }
}

struct symbol* lookup_symbol(struct scope* s, char* name) {
    struct scope* current = s;
    while(current != NULL) {
        if(current->symbols != NULL) {
            struct symbol* sym = dict_get(current->symbols, name, strlen(name) + 1);
            if(sym != NULL) return sym;
        }
        current = current->parent;
    }
    return NULL;
}