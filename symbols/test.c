#include "symbols/symbols.h"
#include "symbols/types.h"
#include "common/ast.h"
#include "common/dict.h"
#include <stdio.h>
#include <stdlib.h>

void _test_get_symbols(struct ast* ast, struct scope* parent) {
    if(ast == NULL || ast->type < AST_UNARY) return;
    struct scope* s = get_symbols(ast, parent);
    if(s == NULL) s = parent;
    struct scope* current = s;
    printf("Symbol tree at ast\n");
    ast_print_n(ast, 2);
    printf("is\n");
    while(current != NULL) {
        printf("%p\n", current);
        if(current->symbols != NULL) {
            for(size_t i = 0; i < current->symbols->sz; i++) {
                struct symbol* sym = current->symbols->v->data[i];
                if(sym != NULL) printf("%s: %d\n", (char*)current->symbols->k->data[i], sym->storage);
                else printf("%s: sym is null\n", (char*)current->symbols->k->data[i]);
            }
        }
        current = current->parent;
    }
    printf("\n");
    switch(ast->type) {
        case AST_UNARY:
            _test_get_symbols(ast->unary.next, s);
            break;
        case AST_BINARY:
            _test_get_symbols(ast->binary.left, s);
            _test_get_symbols(ast->binary.right, s);
            break;
        case AST_TERNARY:
            _test_get_symbols(ast->ternary.left, s);
            _test_get_symbols(ast->ternary.center, s);
            _test_get_symbols(ast->ternary.right, s);
            break;
        case AST_LIST:
            for(size_t i = 0; i < ast->list.sz; i++)
                _test_get_symbols(ast->list.list[i], s);
            break;
        default: break;
    }

    if(s != parent) {
        for(size_t i = 0; i < s->symbols->sz; i++) {
            struct symbol* sym = s->symbols->v->data[i];
            if(sym != NULL) {
                free_type(sym->type);
                if(sym->storage == S_GLOBAL) free(sym->s_id.global.label);
            }
        }
        dict_free(s->symbols);
        free(s);
    }
}

void test_get_symbols(struct ast* ast) {
    _test_get_symbols(ast, NULL);
}