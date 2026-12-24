#ifndef SCOPE_H
#define SCOPE_H

#include "common/ast.h"
#include "common/dict.h"
#include <stddef.h>

struct scope {
    struct scope* parent;
    struct dict* /* char*: struct symbol* */ symbols;
};

struct symbol {
    struct type* type;
};

struct scope* fill_scope(struct ast* ast, struct scope* parent);
struct dict* /* struct ast*, struct scope* */ make_scope_tab(struct ast* ast);
void free_symbol(struct symbol* sym);
void free_scope(struct scope* s);
void free_scope_tab(struct dict* /* struct ast*, struct scope* */ tab);
struct symbol* lookup_symbol(struct scope* s, char* name);

#endif