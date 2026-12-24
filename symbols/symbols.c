#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "symbols/symbols.h"
#include "common/ast.h"
#include "common/dict.h"
#include "common/util.h"

char* get_name(struct ast* ast) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_VAR_PROTO:
        case OP_FUNC_PROTO: {
            struct ast* i_list = ast->ternary.left;
            return strdup(i_list->list.list[i_list->list.sz - 1]->ident.value);
        }
        case OP_ARG: {
            struct ast* i_list = ast->binary.left;
            return strdup(i_list->list.list[i_list->list.sz - 1]->ident.value);
        }
        default: return NULL;
    }
}

// TODO: symbol info
struct symbol* get_symbol(struct ast* ast) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_FUNC_PROTO:
        case OP_VAR_PROTO:
        case OP_ARG: {
            struct symbol* s = xmalloc(sizeof(struct symbol));
            return s;
        }
        default: return NULL;
    }
}

/* Called on entering a new scope */
struct scope* fill_scope(struct ast* ast, struct scope* parent) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    switch(ast->unary.op) {
        case OP_PROGRAM: {
            struct scope* s = xmalloc(sizeof(struct scope));
            s->parent = parent;
            s->symbols = dict_new(ast->list.sz);
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct symbol* sym = get_symbol(ast->list.list[i]);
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
                struct symbol* sym = get_symbol(args->list.list[i]);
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
                struct symbol* sym = get_symbol(ast->list.list[i]);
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
            struct symbol* sym = get_symbol(decl);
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

struct dict* /* struct ast*, struct scope* */ _make_scope_tab(struct ast* ast, struct scope* parent) {
    if(ast == NULL || ast->type < AST_UNARY) return NULL;
    struct scope* s = fill_scope(ast, parent);
    struct dict* d;
    if(s) {
        d = dict_new(1);
        d->k->data[0] = ast;
        d->len[0] = sizeof(struct ast);
        d->v->data[0] = s;
    } else d = dict_new(0);
    struct scope* new_parent = (s == NULL) ? parent : s;
    switch(ast->type) {
        case AST_UNARY: {
            struct dict* next = _make_scope_tab(ast->unary.next, new_parent);
            if(next) d = dict_append(d, next);
            break;
        }
        case AST_BINARY: {
            struct dict* left = _make_scope_tab(ast->binary.left, new_parent);
            if(left) d = dict_append(d, left);
            struct dict* right = _make_scope_tab(ast->binary.right, new_parent);
            if(right) d = dict_append(d, right);
            break;
        }
        case AST_TERNARY: {
            struct dict* left = _make_scope_tab(ast->ternary.left, new_parent);
            if(left) d = dict_append(d, left);
            struct dict* center = _make_scope_tab(ast->ternary.center, new_parent);
            if(center) d = dict_append(d, center);
            struct dict* right = _make_scope_tab(ast->ternary.right, new_parent);
            if(right) d = dict_append(d, right);
            break;
        }
        case AST_LIST: {
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct dict* elem = _make_scope_tab(ast->list.list[i], new_parent);
                if(elem) d = dict_append(d, elem);
            }
            break;
        }
        default: break;
    }
    return d;
}

struct dict* /* struct ast*, struct scope* */ make_scope_tab(struct ast* ast) {
    return _make_scope_tab(ast, NULL);
}

void free_symbol(struct symbol* sym) {
    free(sym);
}

void free_scope(struct scope* s) {
    for(size_t i = 0; i < s->symbols->sz; i++) {
        free(s->symbols->k->data[i]);
        free_symbol(s->symbols->v->data[i]);
    }
    dict_shallow_free(s->symbols);
    free(s);
}

void free_scope_tab(struct dict* /* struct ast*, struct scope* */ tab) {
    for(size_t i = 0; i < tab->sz; i++) {
        free_scope(tab->v->data[i]);
    }
    dict_shallow_free(tab);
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