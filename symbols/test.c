#include "symbols/symbols.h"
#include "common/ast.h"
#include "common/dict.h"
#include <stdio.h>
#include <stdlib.h>

void print_scope(struct scope* s) {
    struct scope* current = s;
    while(current != NULL) {
        for(size_t i = 0; i < current->symbols->sz; i++) {
            char* name = current->symbols->k->data[i];
            struct symbol* sym = current->symbols->v->data[i];
            printf("\t%s: %p\n", name, sym);
        }
        if(current->parent != NULL) printf("\t\t↓\t\n");
        current = current->parent;
    }
}

void test_symbols(struct ast* ast) {
    struct dict* tab = make_scope_tab(ast);
    for(size_t i = 0; i < tab->sz; i++) {
        struct ast* ast = tab->k->data[i];
        struct scope* s = tab->v->data[i];
        printf("Symbols at ast:\n");
        ast_print_n(ast, 2);
        printf("Are:\n");
        print_scope(s);
    }
    free_scope_tab(tab);
}