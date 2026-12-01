#include "ast.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "dict.h"

#define BUFFER_SZ 1048576

enum value {
    VAL_NONE,
    VAL_LITERAL,
    VAL_PTR
};

struct dict_key {
    struct ast* scope_top;
    char ident[];
};

struct dict_val {
    char* type;
    char* replacement;
    enum value replacement_type;
};

static struct dict* vars;
static char buffer[BUFFER_SZ];
static size_t buf_idx = 0;

void emit(char* s) {
    snprintf(&buffer[buf_idx], BUFFER_SZ - buf_idx, "%s", s);
    buf_idx += strlen(s);
}

[[noreturn]] void c_error(struct ast* ast, char* msg) {
    fflush(stdout);
    fprintf(stderr, "%s at %lu:%lu\n", msg, ast->line, ast->col);
    exit(1);
}

/* Returns dict with keys as identifiers and values as struct scoped_type* */
struct dict* get_idents(struct ast* ast) {
    /* Push on entering new scope */
    static struct ast* stack[128] = {0};
    static size_t sp = 128;
    struct dict* dict = NULL;
    if(
        ast == NULL || ast->type == AST_NUMBER || ast->type == AST_IDENT
        || ast->type == AST_CHR || ast->type == AST_STR
    ) return dict;
    bool is_scope = false;
    switch(ast->unary.op) {
        case OP_ARG: {
            dict = dict_new(1);

            char* arg_name = ast->ternary.center->ident.value;
            dict->k = realloc(dict->k, sizeof(struct array) + sizeof(void*));

            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(arg_name) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, arg_name);
            dict->k->data[0] = k;

            dict->len[0] = sizeof(struct dict_key) + strlen(arg_name) + 1;

            dict->v = realloc(dict->v, sizeof(struct array) + sizeof(void*));

            struct dict_val* v = calloc(1, sizeof(struct dict_val));
            v->type = strdup(ast->ternary.left->unary.next->ident.value);
            dict->v->data[0] = v;

            dict->sz = 1;
            break;
        }
        case OP_VAR_PROTO: {
            dict = dict_new(1);

            char* var_name = ast->binary.right->ident.value;
            dict->k = realloc(dict->k, sizeof(struct array) + sizeof(void*));

            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(var_name)+ 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, var_name);
            dict->k->data[0] = k;

            dict->len[0] = sizeof(struct dict_key) + strlen(var_name) + 1;

            dict->v = realloc(dict->v, sizeof(struct array) + sizeof(void*));

            struct dict_val* v = calloc(1, sizeof(struct dict_val));
            v->type = strdup(ast->binary.left->unary.next->ident.value);
            dict->v->data[0] = v;

            dict->sz = 1;
            break;
        }
        case OP_FUNC_PROTO: {
            dict = dict_new(1);

            struct ast* id = ast->ternary.left;
            char* func_name = id->binary.right->ident.value;
            dict->k = realloc(dict->k, sizeof(struct array) + sizeof(void*));

            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(func_name) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, func_name);
            dict->k->data[0] = k;

            dict->len[0] = sizeof(struct dict_key) + strlen(func_name) + 1;

            dict->v = realloc(dict->v, sizeof(struct array) + sizeof(void*));

            struct dict_val* v = calloc(1, sizeof(struct dict_val));

            char* original = id->binary.left->unary.next->ident.value;
            size_t len = strlen(original);
            char* type = malloc(len + 3);
            snprintf(type, len + 3, "f:%s", original);

            v->type = type;
            dict->v->data[0] = v;

            dict->sz = 1;

            if(ast->ternary.right) {
                stack[--sp] = ast->ternary.right;
            } else {
                stack[--sp] = ast;
            }
            is_scope = true;
            goto _case_ternary;
            break;
        }
        case OP_FOR: // TODO: follow compiler.c's method of handling these (don't use generic default-switch)
        case OP_SWITCH_BODY:
        case OP_STMT_BODY:
        case OP_FUNC_BODY:
        case OP_PROGRAM:
            is_scope = true;
            [[fallthrough]];
        default:
            dict = dict_new(0);
            if(is_scope) stack[--sp] = ast;
            switch(ast->type) {
                case AST_UNARY: {
                    struct dict* a = get_idents(ast->unary.next);
                    if(a && a->sz > 0) dict = dict_append(dict, a);
                    else dict_free(a);
                    break;
                }
                case AST_BINARY: {
                    struct dict* a = get_idents(ast->binary.left);
                    if(a && a->sz > 0) dict = dict_append(dict, a);
                    else dict_free(a);

                    struct dict* b = get_idents(ast->binary.right);
                    if(b && b->sz > 0) dict = dict_append(dict, b);
                    else dict_free(b);
                    break;
                }
                case AST_TERNARY:
_case_ternary: {
                    struct dict* a = get_idents(ast->ternary.left);
                    if(a && a->sz > 0) dict = dict_append(dict, a);
                    else dict_free(a);

                    struct dict* b = get_idents(ast->ternary.center);
                    if(b && b->sz > 0) dict = dict_append(dict, b);
                    else dict_free(b);

                    struct dict* c = get_idents(ast->ternary.right);
                    if(c && c->sz > 0) dict = dict_append(dict, c);
                    else dict_free(c);
                    break;
                }
                case AST_LIST: {
                    for(size_t i = 0; i < ast->list.sz; i++) {
                        struct dict* a = get_idents(ast->list.list[i]);
                        if(a && a->sz > 0) dict = dict_append(dict, a);
                        else dict_free(a);
                    }
                    break;
                }
                default: break;
            }
            if(is_scope) sp++;
            break;
    }
    return dict;
}

void do_replacements(struct ast* ast) {
    /* Push on entering new scope */
    static struct ast* stack[128] = {0};
    static size_t sp = 128;
    if(
        ast == NULL || ast->type == AST_NUMBER || ast->type == AST_IDENT
        || ast->type == AST_CHR || ast->type == AST_STR
    ) return;
    char buf[256];
    bool is_scope = false;
    switch(ast->unary.op) {
        case OP_VAR_PROTO: {
            char* var_name = ast->binary.right->ident.value;
            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(var_name) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, var_name);
            struct dict_val* v = dict_get(vars, k,
                sizeof(struct dict_key) + strlen(var_name) + 1
            );
            if(v == NULL) c_error(ast, "Internal error");
            if(k->scope_top->unary.op == OP_PROGRAM) {
                v->replacement = var_name;
                v->replacement_type = VAL_PTR;
                snprintf(buf, 256,
                    "%s: dq 0\n", var_name
                );
                emit(buf);
            } else {
                // TODO: stack variables
            }
            free(k);

            break;
        }
        case OP_ARG: {
            char* arg_name = ast->ternary.center->ident.value;
            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(arg_name) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, arg_name);
            struct dict_val* v = dict_get(vars, k,
                sizeof(struct dict_key) + strlen(arg_name) + 1
            );
            free(k);

            if(v == NULL) c_error(ast, "Internal error");
            if(ast->ternary.right->number.value) {
                snprintf(buf, 256, 
                    "rbp + %lu",
                    16 // TODO: allocation
                );
                v->replacement = strdup(buf);
                v->replacement_type = VAL_PTR;
            } else {
                snprintf(buf, 256, 
                    "[rbp + %lu]",
                    16 // TODO: allocation
                );
                v->replacement = strdup(buf);
                v->replacement_type = VAL_LITERAL;
            }
            break;
        }
        case OP_FUNC_PROTO: {
            char* func_name = ast->ternary.left->binary.right->ident.value;
            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(func_name) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, func_name);
            struct dict_val* v = dict_get(vars, k,
                sizeof(struct dict_key) + strlen(func_name) + 1
            );
            free(k);

            if(v == NULL) c_error(ast, "Internal error");
            v->replacement = func_name;
            v->replacement_type = VAL_PTR;
            
            if(ast->ternary.right) {
                stack[--sp] = ast->ternary.right;
            } else {
                stack[--sp] = ast;
            }
            is_scope = true;
            goto _case_ternary;
            break;
        }

        case OP_FOR:
        case OP_SWITCH_BODY:
        case OP_STMT_BODY:
        case OP_FUNC_BODY:
        case OP_PROGRAM:
            is_scope = true;
            [[fallthrough]];
        default: {
            if(is_scope) stack[--sp] = ast;
            switch(ast->type) {
                case AST_UNARY:
                    do_replacements(ast->unary.next);
                    break;
                case AST_BINARY:
                    do_replacements(ast->binary.left);
                    do_replacements(ast->binary.right);
                    break;
                case AST_TERNARY:
_case_ternary:
                    do_replacements(ast->ternary.left);
                    do_replacements(ast->ternary.center);
                    do_replacements(ast->ternary.right);
                    break;
                case AST_LIST:
                    for(size_t i = 0; i < ast->list.sz; i++)
                        do_replacements(ast->list.list[i]);
                    break;
                default: break;
            }
            if(is_scope) sp++;
            break;
        }
    }
}

// TODO: types
enum value do_compile(struct ast* ast) {
    if(ast == NULL) return VAL_NONE;
    /* Push on entering new scope */
    static struct ast* stack[128] = {0};
    static size_t sp = 128;
    switch(ast->type) {
        case AST_NUMBER: {
            char buf[256];
            snprintf(buf, 256, "    mov rax, %d\n", ast->number.value);
            emit(buf);
            return VAL_LITERAL;
        }
        case AST_IDENT: {
            char buf[256];
            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(ast->ident.value) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, ast->ident.value);
            struct dict_val* v = dict_get(vars, k,
                sizeof(struct dict_key) + strlen(ast->ident.value) + 1
            );
            size_t i = sp;
            while(i < 128 && !(v && v->replacement)) {
                k->scope_top = stack[i];
                v = dict_get(vars, k,
                    sizeof(struct dict_key) + strlen(ast->ident.value) + 1
                );
                printf("searched %s %p(%s) at %lu\n",
                    k->ident, k->scope_top,
                    op_strings[k->scope_top->unary.op],
                    i
                );
                i++;
            }
            if(v && v->replacement) {
                snprintf(buf, 256, "    mov rax, %s\n", v->replacement);
                emit(buf);
            } else {
                snprintf(buf, 256, "Symbol %s not defined", ast->ident.value);
                c_error(ast, buf);
            }
            free(k);
            return v->replacement_type;
        }
        case AST_CHR: {
            char buf[256];
            snprintf(buf, 256, "    mov rax, %d\n", (unsigned int)ast->chr.value);
            emit(buf);
            return VAL_LITERAL;
        }
        case AST_STR: {
            // TODO: strings
            break;
        }
        default:
            switch(ast->unary.op) {
                case OP_POST_INC: {
                    enum value v = do_compile(ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    inc rax\n");
                            break;
                        case VAL_PTR:
                            emit("    inc [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_POST_DEC: {
                    enum value v = do_compile(ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    dec rax\n");
                            break;
                        case VAL_PTR:
                            emit("    dec [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_CALL: {
                    struct ast* args = ast->binary.right;
                    for(int i = args->list.sz - 1; i >= 0; i--) {
                        enum value v = do_compile(args->list.list[i]);
                        switch(v) {
                            case VAL_LITERAL:
                                emit("    push rax\n");
                                break;
                            case VAL_PTR:
                                emit("    push [rax]\n");
                                break;
                            default:
                                c_error(ast, "Expected rvalue");
                                break;
                        }
                    }
                    do_compile(ast->binary.left);
                    emit("    call rax\n");
                    for(size_t i = 0; i < args->list.sz; i++) {
                        emit("    add rsp, 8\n");
                    }
                    break;
                }
                case OP_ARRAY_DEREF: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    pop rbx\n");

                    emit("    mov rax, [rbx + rcx]\n");
                    break;
                }
                case OP_PRE_INC: { // TODO: proper pre inc and dec
                    enum value v = do_compile(ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    inc rax\n");
                            break;
                        case VAL_PTR:
                            emit("    inc [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_PRE_DEC: {
                    enum value v = do_compile(ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    dec rax\n");
                            break;
                        case VAL_PTR:
                            emit("    dec [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_UNARY_PLUS:
                    break;
                case OP_UNARY_MINUS: {
                    enum value v = do_compile(ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    neg rax\n");
                            break;
                        case VAL_PTR:
                            emit("    neg [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_BOOLINV: {
                    enum value v = do_compile(ast->unary.next);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    test rax, rax\n");
                    emit("    setz al\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_LOGINV: {
                    enum value v = do_compile(ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    not rax\n");
                            break;
                        case VAL_PTR:
                            emit("    not [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_DEREF: {
                    enum value v = do_compile(ast->unary.next);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    mov rax, [rax]\n");
                    break;
                }
                case OP_REF:
                    break;
                case OP_MUL: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    mul rcx\n");
                            break;
                        case VAL_PTR:
                            emit("    mul [rcx]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    break;
                }
                case OP_DIV: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    mov rcx, rax\n");
                    emit("    xor rdx, rdx\n");
                    emit("    pop rax\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    div rcx\n");
                            break;
                        case VAL_PTR:
                            emit("    div [rcx]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    break;
                }
                case OP_MOD: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    mov rcx, rax\n");
                    emit("    xor rdx, rdx\n");
                    emit("    pop rax\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    div rcx\n");
                            break;
                        case VAL_PTR:
                            emit("    div [rcx]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    mov rax, rdx\n");
                    break;
                }
                case OP_ADD: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    pop rcx\n");
                    emit("    add rax, rcx\n");
                    break;
                }
                case OP_SUB: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    pop rax\n");
                    emit("    sub rax, rcx\n");
                    break;
                }
                case OP_LSHIFT: { // TODO: shift by full size number
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    pop rax\n");
                    emit("    shl rax, cl\n");
                    break;
                }
                case OP_RSHIFT: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    pop rax\n");
                    emit("    shr rax, cl\n");
                    break;
                }
                case OP_LESS: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    setb al\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_LEQ: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    setbe al\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_GREATER: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    seta al\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_GEQ: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    setae al\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_EQUALTO: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    sete al\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_NEQ: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    emit("    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit("    setne al\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_AND: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    pop rcx\n");
                    emit("    and rax, rcx\n");
                    break;
                }
                case OP_XOR: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    pop rcx\n");
                    emit("    xor rax, rcx\n");
                    break;
                }
                case OP_OR: {
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    push rax\n");
                            break;
                        case VAL_PTR:
                            emit("    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(ast->binary.right);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    pop rcx\n");
                    emit("    or rax, rcx\n");
                    break;
                }
                case OP_BOOLAND: {
                    enum value v = do_compile(ast->binary.left);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    test rax, rax\n");
                    emit("    setnz al\n");
                    emit("    push rax\n");
                    v = do_compile(ast->binary.right);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    test rax, rax\n");
                    emit("    setnz al\n");
                    emit("    pop rbx\n");
                    emit("    and al, bl\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_BOOLOR: {
                    enum value v = do_compile(ast->binary.left);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    test rax, rax\n");
                    emit("    setnz al\n");
                    emit("    push rax\n");
                    v = do_compile(ast->binary.right);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    test rax, rax\n");
                    emit("    setnz al\n");
                    emit("    pop bl\n");
                    emit("    or al, bl\n");
                    emit("    movzx rax, al\n");
                    break;
                }
                case OP_TERNARY:
                    break; // TODO: ternary
                case OP_ASSIGN: {
                    enum value v = do_compile(ast->binary.left);
                    if(v != VAL_PTR) c_error(ast, "Invalid lvalue for assign");
                    emit("    push rax\n");
                    v = do_compile(ast->binary.right);
                    emit("    pop rbx\n");
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    mov [rbx], rax\n");
                    break;
                }
                case OP_COMMA:
                    do_compile(ast->binary.left);
                    do_compile(ast->binary.right);
                    break;

                case OP_WHILE: {
                    char buf[256];
                    snprintf(buf, 256, "_while_%p:\n", ast);
                    emit(buf);

                    do_compile(ast->binary.left);

                    emit("    test rax, rax\n");
                    snprintf(buf, 256, "    jz _end_while_%p\n", ast);
                    emit(buf);

                    do_compile(ast->binary.right);

                    snprintf(buf, 256, "    jmp _while_%p\n", ast);
                    emit(buf);

                    snprintf(buf, 256, "_end_while_%p:\n", ast);
                    emit(buf);
                    break;
                }
                case OP_SWITCH: {
                    struct ast* body = ast->binary.right;
                    stack[--sp] = body;
                    enum value v = do_compile(ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit("    mov rdx, rax\n");
                            break;
                        case VAL_PTR:
                            emit("    mov rdx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    char buf[256];
                    for(size_t i = 0; i < body->list.sz; i++) {
                        struct ast* elem = body->list.list[i];
                        switch(elem->unary.op) {
                            case OP_CASE:
                                v = do_compile(elem->unary.next);
                                if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                                emit("    cmp rdx, rax\n");
                                snprintf(buf, 256, "    je _case_%p\n", elem);
                                emit(buf);
                                break;
                            case OP_DEFAULT:
                                snprintf(buf, 256, "    jmp _default_%p\n", elem);
                                emit(buf);
                                break;
                            default: break;
                        }
                    }
                    for(size_t i = 0; i < body->list.sz; i++) {
                        struct ast* elem = body->list.list[i];
                        switch(elem->unary.op) {
                            case OP_CASE:
                                snprintf(buf, 256, "_case_%p:\n", elem);
                                emit(buf);
                                break;
                            case OP_DEFAULT:
                                snprintf(buf, 256, "_default_%p:\n", elem);
                                emit(buf);
                                break;
                            default:
                                do_compile(elem);
                                break;
                        }
                    }
                    sp++;
                    break;
                }
                case OP_RETURN: {
                    enum value v = do_compile(ast->unary.next);
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    leave\n");
                    emit("    ret\n");
                    break;
                }
                case OP_IF: {
                    do_compile(ast->ternary.left);
                    emit("    test rax, rax\n");
                    char buf[256];
                    snprintf(buf, 256, "    jz _else_%p\n", ast);
                    emit(buf);
                    do_compile(ast->ternary.center);
                    snprintf(buf, 256, "    jmp _end_if_%p\n", ast);
                    emit(buf);
                    snprintf(buf, 256, "_else_%p:\n", ast);
                    emit(buf);
                    do_compile(ast->ternary.right);
                    snprintf(buf, 256, "_end_if_%p:\n", ast);
                    emit(buf);
                    break;
                }
                case OP_GOTO: {
                    char buf[256];
                    snprintf(buf, 256, "    jmp %s\n", ast->unary.next->ident.value);
                    emit(buf);
                    break;
                }
                case OP_FOR: {
                    stack[--sp] = ast;
                    struct ast* clause = ast->binary.left;
                    
                    do_compile(clause->ternary.left);

                    char buf[256];
                    snprintf(buf, 256, "_for_%p:\n", ast);
                    emit(buf);

                    do_compile(clause->ternary.center);

                    emit("    test rax, rax\n");
                    snprintf(buf, 256, "    jz _end_for_%p\n", ast);
                    emit(buf);

                    do_compile(ast->binary.right);
                    do_compile(clause->ternary.right);

                    snprintf(buf, 256, "    jmp _for_%p\n", ast);
                    emit(buf);

                    snprintf(buf, 256, "_end_for_%p:\n", ast);
                    emit(buf);
                    sp++;
                    break;
                }
                case OP_DO_WHILE: {
                    char buf[256];
                    snprintf(buf, 256, "_dowhile_%p:\n", ast);
                    emit(buf);
                    do_compile(ast->binary.right);
                    do_compile(ast->binary.left);
                    emit("    test rax, rax\n");
                    snprintf(buf, 256, "    jnz _dowhile_%p\n", ast);
                    emit(buf);
                    break;
                }
                case OP_BREAK:
                    break; // TODO: break

                case OP_STMT_BODY:
                case OP_FUNC_BODY:
                case OP_PROGRAM:
                    stack[--sp] = ast;
                    for(size_t i = 0; i < ast->list.sz; i++)
                        do_compile(ast->list.list[i]);
                    sp++;
                    break;

                case OP_FUNC_PROTO: {
                    struct ast* body = ast->ternary.right;
                    if(body) {
                        char buf[256];
                        char* func_name = ast->ternary.left->binary.right->ident.value;
                        snprintf(buf, 256, "%s:\n",
                            func_name
                        );
                        emit(buf);
                        emit("push rbp\n");
                        emit("mov rbp, rsp\n");
                        for(size_t i = 0; i < body->list.sz; i++)
                            do_compile(body->list.list[i]);
                    }
                    break;
                }
                
                default:
                    break;
            }
    }
    return VAL_LITERAL;
}

void compile(struct ast* ast) {
    vars = get_idents(ast);

    printf("{\n");
    for(size_t i = 0; i < vars->sz; i++) {
        struct dict_key* k = vars->k->data[i];
        struct dict_val* v = vars->v->data[i];
        printf("    %s %p(%s): %s\n",
            k->ident, k->scope_top,
            op_strings[k->scope_top->unary.op],
            v->type
        );
    }
    printf("}\n");

    do_replacements(ast);

    printf("{\n");
    for(size_t i = 0; i < vars->sz; i++) {
        struct dict_key* k = vars->k->data[i];
        struct dict_val* v = vars->v->data[i];
        printf("    %s %p(%s): %s; %s %u \n",
            k->ident, k->scope_top,
            op_strings[k->scope_top->unary.op],
            v->type,
            v->replacement, v->replacement_type
        );
    }
    printf("}\n");

    do_compile(ast);

    fprintf(stderr, "\
section .text\
global _start\
_start:\
    call main\
    mov rdi, rax\
    mov rax, 60\
    syscall\
\
");
    fprintf(stderr, "%s", buffer);

    dict_free(vars);
}