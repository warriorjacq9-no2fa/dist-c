#include "compiler.h"
#include "symbols.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "dict.h"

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
};

void emit(struct compiler* c, char* s) {
    snprintf(&c->buffer[c->buf_idx], BUFFER_SZ - c->buf_idx, "%s", s);
    c->buf_idx += strlen(s);
}

[[noreturn]] void c_error(struct ast* ast, char* msg) {
    fflush(stdout);
    fprintf(stderr, "%s at %lu:%lu\n", msg, ast->line, ast->col);
    exit(1);
}

size_t alloc_stack_var(struct compiler* c, struct ast* ast) {
    if(ast->unary.op != OP_FUNC_BODY)
        c_error(ast, "Internal error: alloc_stack_var");

    size_t* s = dict_get(c->stack_vars, ast, sizeof(struct ast));
    if(s) {
        *s += 8;
        return *s;
    } else {
        struct dict* append = dict_new(1);
        append->k->data[0] = ast;
        size_t* val = malloc(sizeof(size_t));
        *val = 8;
        append->v->data[0] = val;
        append->len[0] = sizeof(struct ast);
        c->stack_vars = dict_append(c->stack_vars, append);
        return *val;
    }
}

size_t get_n_stack_vars(struct compiler* c, struct ast* ast) {
    size_t* s = dict_get(c->stack_vars, ast, sizeof(struct ast));
    if(s) return *s / 8;
    else return 0;
}

size_t alloc_arg(struct compiler* c, struct ast* ast) {
    if(ast->unary.op != OP_FUNC_BODY)
        c_error(ast, "Internal error: alloc_arg");

    size_t* s = dict_get(c->args, ast, sizeof(struct ast));
    if(s) {
        *s += 8;
        return *s;
    } else {
        struct dict* append = dict_new(1);
        append->k->data[0] = ast;
        size_t* val = malloc(sizeof(size_t));
        *val = 16;
        append->v->data[0] = val;
        append->len[0] = sizeof(struct ast);
        c->args = dict_append(c->args, append);
        return *val;
    }
}

int64_t static_eval(struct ast* ast) {
    if(ast == NULL) return 0;
    switch(ast->type) {
        case AST_NUMBER:
            return ast->number.value;
        case AST_IDENT:
            goto _err;
        case AST_CHR:
            return (int)ast->chr.value;
        case AST_STR:
            return 0; // TODO: strings
        default:
            switch(ast->unary.op) {
                case OP_POST_INC:
                    return static_eval(ast->unary.next) + 1;
                case OP_POST_DEC:
                    return static_eval(ast->unary.next) - 1;
                case OP_CALL:
                case OP_CALL_ARGS:
                case OP_ARRAY_DEREF:
                    goto _err;
                case OP_PRE_INC: // TODO: proper pre inc and dec
                    return static_eval(ast->unary.next) + 1;
                case OP_PRE_DEC:
                    return static_eval(ast->unary.next) - 1;
                case OP_UNARY_PLUS:
                    return static_eval(ast->unary.next);
                case OP_UNARY_MINUS:
                    return -static_eval(ast->unary.next);
                case OP_BOOLINV:
                    return !static_eval(ast->unary.next);
                case OP_LOGINV:
                    return ~static_eval(ast->unary.next);
                case OP_TYPECAST: return 0; // TODO: types
                case OP_DEREF:
                case OP_REF:
                    goto _err;
                case OP_MUL:
                    return static_eval(ast->binary.left) *
                        static_eval(ast->binary.right);
                case OP_DIV:
                    return static_eval(ast->binary.left) /
                        static_eval(ast->binary.right);
                case OP_MOD:
                    return static_eval(ast->binary.left) %
                        static_eval(ast->binary.right);
                case OP_ADD:
                    return static_eval(ast->binary.left) +
                        static_eval(ast->binary.right);
                case OP_SUB:
                    return static_eval(ast->binary.left) -
                        static_eval(ast->binary.right);
                case OP_LSHIFT:
                    return static_eval(ast->binary.left) <<
                        static_eval(ast->binary.right);
                case OP_RSHIFT:
                    return static_eval(ast->binary.left) >>
                        static_eval(ast->binary.right);
                case OP_LESS:
                    return static_eval(ast->binary.left) <
                        static_eval(ast->binary.right);
                case OP_LEQ:
                    return static_eval(ast->binary.left) <=
                        static_eval(ast->binary.right);
                case OP_GREATER:
                    return static_eval(ast->binary.left) >
                        static_eval(ast->binary.right);
                case OP_GEQ:
                    return static_eval(ast->binary.left) >=
                        static_eval(ast->binary.right);
                case OP_EQUALTO:
                    return static_eval(ast->binary.left) ==
                        static_eval(ast->binary.right);
                case OP_NEQ:
                    return static_eval(ast->binary.left) !=
                        static_eval(ast->binary.right);
                case OP_AND:
                    return static_eval(ast->binary.left) &
                        static_eval(ast->binary.right);
                case OP_XOR:
                    return static_eval(ast->binary.left) ^
                        static_eval(ast->binary.right);
                case OP_OR:
                    return static_eval(ast->binary.left) |
                        static_eval(ast->binary.right);
                case OP_BOOLAND:
                    return static_eval(ast->binary.left) &&
                        static_eval(ast->binary.right);
                case OP_BOOLOR:
                    return static_eval(ast->binary.left) ||
                        static_eval(ast->binary.right);
                case OP_TERNARY:
                    if(static_eval(ast->ternary.left))
                        return static_eval(ast->ternary.center);
                    else
                        return static_eval(ast->ternary.right);
                case OP_ASSIGN: goto _err;
                case OP_COMMA:
                    static_eval(ast->binary.left);
                    return static_eval(ast->binary.right);
                default: goto _err;
            }
    }
_err:
    ast_print(ast);
    c_error(ast, "Value must be known at compile time\n");
}

struct dict* get_idents(struct compiler* c, struct ast* ast) {
    /* Push on entering new scope */
    static struct ast* stack[128] = {0};
    static size_t sp = 128;
    struct dict* dict = NULL;
    if(
        ast == NULL || ast->type == AST_NUMBER || ast->type == AST_IDENT
        || ast->type == AST_CHR || ast->type == AST_STR
    ) return dict;
    char buf[256];
    switch(ast->unary.op) {
        case OP_ARG: {
            dict = dict_new(1);

            char* arg_name = ast->ternary.center->ident.value;

            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(arg_name) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, arg_name);
            dict->k->data[0] = k;

            dict->len[0] = sizeof(struct dict_key) + strlen(arg_name) + 1;

            struct dict_val* v = calloc(1, sizeof(struct dict_val));
            v->type = strdup(ast->ternary.left->unary.next->ident.value);
            snprintf(buf, 256, 
                "[rbp + %lu]",
                alloc_arg(c, stack[sp])
            );
            v->replacement = strdup(buf);

            dict->v->data[0] = v;

            dict->sz = 1;
            break;
        }
        case OP_VAR_PROTO: {
            dict = dict_new(1);

            struct ast* proto = ast->binary.left;

            char* var_name = proto->binary.right->ident.value;

            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(var_name)+ 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, var_name);
            dict->k->data[0] = k;

            dict->len[0] = sizeof(struct dict_key) + strlen(var_name) + 1;

            struct dict_val* v = calloc(1, sizeof(struct dict_val));
            v->type = strdup(proto->binary.left->unary.next->ident.value);
            if(k->scope_top->unary.op == OP_PROGRAM) {
                snprintf(buf, 256, 
                    "[rel %s]",
                    var_name
                );
                v->replacement = strdup(buf);
                if(ast->binary.right) {
                    snprintf(buf, 256,
                        "%s: dq %ld\n", var_name,
                        static_eval(ast->binary.right->binary.right)
                    );
                } else {
                    snprintf(buf, 256,
                        "%s: dq 0\n", var_name
                    );
                }
                emit(c, buf);
            } else {
                size_t i = sp;
                while(i < 128 && stack[i]->unary.op != OP_FUNC_BODY) i++;
                if(i == 128) c_error(ast, "Internal error: get_idents\n");

                snprintf(buf, 256, 
                    "[rbp - %lu]",
                    alloc_stack_var(c, stack[i])
                );
                v->replacement = strdup(buf);
            }

            dict->v->data[0] = v;

            dict->sz = 1;
            break;
        }
        case OP_FUNC_PROTO: {
            if(ast->ternary.right == NULL) break;
            dict = dict_new(1);

            struct ast* id = ast->ternary.left;
            char* func_name = id->binary.right->ident.value;

            struct dict_key* k = malloc(sizeof(struct dict_key) +
                strlen(func_name) + 1
            );
            k->scope_top = stack[sp];
            strcpy(k->ident, func_name);
            dict->k->data[0] = k;

            dict->len[0] = sizeof(struct dict_key) + strlen(func_name) + 1;

            struct dict_val* v = calloc(1, sizeof(struct dict_val));

            char* original = id->binary.left->unary.next->ident.value;
            size_t len = strlen(original);
            char* type = malloc(len + 3);
            snprintf(type, len + 3, "f:%s", original);

            v->type = type;
            snprintf(buf, 256, 
                "[rel %s]",
                func_name
            );
            v->replacement = strdup(buf);

            dict->v->data[0] = v;

            dict->sz = 1;

            stack[--sp] = ast->ternary.right;
            struct dict* left = get_idents(c, ast->ternary.left);
            if(left && left->sz > 0) dict = dict_append(dict, left);
            else dict_free(left);

            struct dict* center = get_idents(c, ast->ternary.center);
            if(center && center->sz > 0) dict = dict_append(dict, center);
            else dict_free(center);

            struct dict* right = get_idents(c, ast->ternary.right);
            if(right && right->sz > 0) dict = dict_append(dict, right);
            else dict_free(right);
            sp++;

            break;
        }

        case OP_IF:
        case OP_FOR_CLAUSE:
        // Ternary
            dict = dict_new(0);
            stack[--sp] = ast;
            struct dict* left = get_idents(c, ast->ternary.left);
            if(left && left->sz > 0) dict = dict_append(dict, left);
            else dict_free(left);

            struct dict* center = get_idents(c, ast->ternary.center);
            if(center && center->sz > 0) dict = dict_append(dict, center);
            else dict_free(center);

            struct dict* right = get_idents(c, ast->ternary.right);
            if(right && right->sz > 0) dict = dict_append(dict, right);
            else dict_free(right);
            sp++;
            break;

        case OP_WHILE:
        case OP_SWITCH:
        case OP_FOR:
        case OP_DO_WHILE:
        // Binary
            dict = dict_new(0);
            left = get_idents(c, ast->binary.left);
            if(left && left->sz > 0) dict = dict_append(dict, left);
            else dict_free(left);

            right = get_idents(c, ast->binary.right);
            if(right && right->sz > 0) dict = dict_append(dict, right);
            else dict_free(right);
            break;
        
        case OP_ARG_LIST:
        // List
            dict = dict_new(0);
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct dict* elem = get_idents(c, ast->list.list[i]);
                if(elem && elem->sz > 0) dict = dict_append(dict, elem);
                else dict_free(elem);
            }
            break;

        case OP_SWITCH_BODY:
        case OP_STMT_BODY:
        case OP_FUNC_BODY:
        case OP_PROGRAM:
        // List, push
            stack[--sp] = ast;
            dict = dict_new(0);
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct dict* elem = get_idents(c, ast->list.list[i]);
                if(elem && elem->sz > 0) dict = dict_append(dict, elem);
                else dict_free(elem);
            }
            sp++;
            break;

        default: break;
    }
    return dict;
}

char* get_replacement(struct compiler* c, struct ast** stack, size_t sp, char* ident) {
    struct dict_key* k = malloc(sizeof(struct dict_key) +
        strlen(ident) + 1
    );
    k->scope_top = stack[sp];
    strcpy(k->ident, ident);
    struct dict_val* v = dict_get(c->vars, k,
        sizeof(struct dict_key) + strlen(ident) + 1
    );
    size_t i = sp;
    while(i < 128 && !(v && v->replacement)) {
        k->scope_top = stack[i];
        v = dict_get(c->vars, k,
            sizeof(struct dict_key) + strlen(ident) + 1
        );
        printf("searched %s %p(%s) at %lu\n",
            k->ident, k->scope_top,
            op_strings[k->scope_top->unary.op],
            i
        );
        i++;
    }
    free(k);
    if(v == NULL) return NULL;
    else return v->replacement;
}

// TODO: types
enum value do_compile(struct compiler* c, struct ast* ast) {
    if(ast == NULL) return VAL_NONE;
    /* Push on entering new scope */
    static struct ast* stack[128] = {0};
    static size_t sp = 128;
    switch(ast->type) {
        case AST_NUMBER: {
            char buf[256];
            snprintf(buf, 256, "    mov rax, %d\n", ast->number.value);
            emit(c, buf);
            return VAL_LITERAL;
        }
        case AST_IDENT: {
            char* replacement = get_replacement(c, stack, sp, ast->ident.value);
            char buf[256];
            if(replacement) {
                snprintf(buf, 256, "    lea rax, %s\n", replacement);
                emit(c, buf);
            } else {
                snprintf(buf, 256, "Symbol %s not defined", ast->ident.value);
                c_error(ast, buf);
            }
            return VAL_PTR;
        }
        case AST_CHR: {
            char buf[256];
            snprintf(buf, 256, "    mov rax, %d\n", (unsigned int)ast->chr.value);
            emit(c, buf);
            return VAL_LITERAL;
        }
        case AST_STR: {
            // TODO: strings
            break;
        }
        default:
            switch(ast->unary.op) {
                case OP_POST_INC: {
                    enum value v = do_compile(c, ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    inc rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    inc [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_POST_DEC: {
                    enum value v = do_compile(c, ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    dec rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    dec [rax]\n");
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
                        enum value v = do_compile(c, args->list.list[i]);
                        switch(v) {
                            case VAL_LITERAL:
                                emit(c, "    push rax\n");
                                break;
                            case VAL_PTR:
                                emit(c, "    push [rax]\n");
                                break;
                            default:
                                c_error(ast, "Expected rvalue");
                                break;
                        }
                    }
                    do_compile(c, ast->binary.left);
                    emit(c, "    call rax\n");
                    for(size_t i = 0; i < args->list.sz; i++) {
                        emit(c, "    add rsp, 8\n");
                    }
                    break;
                }
                case OP_ARRAY_DEREF: {
                    enum value v = do_compile(c, ast->binary.left);
                    emit(c, "    push rax\n");
                    v = do_compile(c, ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    pop rbx\n");

                    emit(c, "    mov rax, [rbx + rcx]\n");
                    break;
                }
                case OP_PRE_INC: { // TODO: proper pre inc and dec
                    enum value v = do_compile(c, ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    inc rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    inc [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_PRE_DEC: {
                    enum value v = do_compile(c, ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    dec rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    dec [rax]\n");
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
                    enum value v = do_compile(c, ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    neg rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    neg [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_BOOLINV: {
                    enum value v = do_compile(c, ast->unary.next);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    test rax, rax\n");
                    emit(c, "    setz al\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_LOGINV: {
                    enum value v = do_compile(c, ast->unary.next);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    not rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    not [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    break;
                }
                case OP_DEREF: {
                    enum value v = do_compile(c, ast->unary.next);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    mov rax, [rax]\n");
                    break;
                }
                case OP_REF:
                    break; // TODO: ref
                case OP_MUL: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    pop rcx\n");
                    emit(c, "    mul rcx\n");
                    break;
                }
                case OP_DIV: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    mov rcx, rax\n");
                    emit(c, "    xor rdx, rdx\n");
                    emit(c, "    pop rax\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    div rcx\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    div [rcx]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    break;
                }
                case OP_MOD: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    mov rcx, rax\n");
                    emit(c, "    xor rdx, rdx\n");
                    emit(c, "    pop rax\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    div rcx\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    div [rcx]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    mov rax, rdx\n");
                    break;
                }
                case OP_ADD: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    pop rcx\n");
                    emit(c, "    add rax, rcx\n");
                    break;
                }
                case OP_SUB: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    pop rax\n");
                    emit(c, "    sub rax, rcx\n");
                    break;
                }
                case OP_LSHIFT: { // TODO: shift by full size number
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    pop rax\n");
                    emit(c, "    shl rax, cl\n");
                    break;
                }
                case OP_RSHIFT: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    mov rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    mov rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    pop rax\n");
                    emit(c, "    shr rax, cl\n");
                    break;
                }
                case OP_LESS: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    setb al\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_LEQ: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    setbe al\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_GREATER: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    seta al\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_GEQ: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    setae al\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_EQUALTO: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    sete al\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_NEQ: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    pop rcx\n");
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    cmp rcx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    cmp rcx, [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected rvalue");
                            break;
                    }
                    emit(c, "    setne al\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_AND: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    pop rcx\n");
                    emit(c, "    and rax, rcx\n");
                    break;
                }
                case OP_XOR: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    pop rcx\n");
                    emit(c, "    xor rax, rcx\n");
                    break;
                }
                case OP_OR: {
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    push rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    push [rax]\n");
                            break;
                        default:
                            c_error(ast, "Expected lvalue");
                            break;
                    }
                    v = do_compile(c, ast->binary.right);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    pop rcx\n");
                    emit(c, "    or rax, rcx\n");
                    break;
                }
                case OP_BOOLAND: {
                    enum value v = do_compile(c, ast->binary.left);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    test rax, rax\n");
                    emit(c, "    setnz al\n");
                    emit(c, "    push rax\n");
                    v = do_compile(c, ast->binary.right);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    test rax, rax\n");
                    emit(c, "    setnz al\n");
                    emit(c, "    pop rbx\n");
                    emit(c, "    and al, bl\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_BOOLOR: {
                    enum value v = do_compile(c, ast->binary.left);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    test rax, rax\n");
                    emit(c, "    setnz al\n");
                    emit(c, "    push rax\n");
                    v = do_compile(c, ast->binary.right);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    test rax, rax\n");
                    emit(c, "    setnz al\n");
                    emit(c, "    pop rbx\n");
                    emit(c, "    or al, bl\n");
                    emit(c, "    movzx rax, al\n");
                    break;
                }
                case OP_TERNARY:
                    break; // TODO: ternary
                case OP_ASSIGN: {
                    enum value v = do_compile(c, ast->binary.left);
                    if(v != VAL_PTR) c_error(ast, "Invalid lvalue for assign");
                    emit(c, "    push rax\n");
                    v = do_compile(c, ast->binary.right);
                    emit(c, "    pop rbx\n");
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    mov [rbx], rax\n");
                    break;
                }
                case OP_COMMA:
                    do_compile(c, ast->binary.left);
                    do_compile(c, ast->binary.right);
                    break;

                case OP_WHILE: {
                    char buf[256];
                    snprintf(buf, 256, "_while_%p:\n", ast);
                    emit(c, buf);

                    do_compile(c, ast->binary.left);

                    emit(c, "    test rax, rax\n");
                    snprintf(buf, 256, "    jz _end_while_%p\n", ast);
                    emit(c, buf);

                    do_compile(c, ast->binary.right);

                    snprintf(buf, 256, "    jmp _while_%p\n", ast);
                    emit(c, buf);

                    snprintf(buf, 256, "_end_while_%p:\n", ast);
                    emit(c, buf);
                    break;
                }
                case OP_SWITCH: {
                    struct ast* body = ast->binary.right;
                    stack[--sp] = body;
                    enum value v = do_compile(c, ast->binary.left);
                    switch(v) {
                        case VAL_LITERAL:
                            emit(c, "    mov rdx, rax\n");
                            break;
                        case VAL_PTR:
                            emit(c, "    mov rdx, [rax]\n");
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
                                v = do_compile(c, elem->unary.next);
                                if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                                emit(c, "    cmp rdx, rax\n");
                                snprintf(buf, 256, "    je _case_%p\n", elem);
                                emit(c, buf);
                                break;
                            case OP_DEFAULT:
                                snprintf(buf, 256, "    jmp _default_%p\n", elem);
                                emit(c, buf);
                                break;
                            default: break;
                        }
                    }
                    for(size_t i = 0; i < body->list.sz; i++) {
                        struct ast* elem = body->list.list[i];
                        switch(elem->unary.op) {
                            case OP_CASE:
                                snprintf(buf, 256, "_case_%p:\n", elem);
                                emit(c, buf);
                                break;
                            case OP_DEFAULT:
                                snprintf(buf, 256, "_default_%p:\n", elem);
                                emit(c, buf);
                                break;
                            default:
                                do_compile(c, elem);
                                break;
                        }
                    }
                    sp++;
                    break;
                }
                case OP_RETURN: {
                    enum value v = do_compile(c, ast->unary.next);
                    if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                    emit(c, "    leave\n");
                    emit(c, "    ret\n");
                    break;
                }
                case OP_IF: {
                    do_compile(c, ast->ternary.left);
                    emit(c, "    test rax, rax\n");
                    char buf[256];
                    snprintf(buf, 256, "    jz _else_%p\n", ast);
                    emit(c, buf);
                    do_compile(c, ast->ternary.center);
                    snprintf(buf, 256, "    jmp _end_if_%p\n", ast);
                    emit(c, buf);
                    snprintf(buf, 256, "_else_%p:\n", ast);
                    emit(c, buf);
                    do_compile(c, ast->ternary.right);
                    snprintf(buf, 256, "_end_if_%p:\n", ast);
                    emit(c, buf);
                    break;
                }
                case OP_GOTO: {
                    char buf[256];
                    snprintf(buf, 256, "    jmp %s\n", ast->unary.next->ident.value);
                    emit(c, buf);
                    break;
                }
                case OP_FOR: {
                    stack[--sp] = ast;
                    struct ast* clause = ast->binary.left;
                    
                    do_compile(c, clause->ternary.left);

                    char buf[256];
                    snprintf(buf, 256, "_for_%p:\n", ast);
                    emit(c, buf);

                    do_compile(c, clause->ternary.center);

                    emit(c, "    test rax, rax\n");
                    snprintf(buf, 256, "    jz _end_for_%p\n", ast);
                    emit(c, buf);

                    do_compile(c, ast->binary.right);
                    do_compile(c, clause->ternary.right);

                    snprintf(buf, 256, "    jmp _for_%p\n", ast);
                    emit(c, buf);

                    snprintf(buf, 256, "_end_for_%p:\n", ast);
                    emit(c, buf);
                    sp++;
                    break;
                }
                case OP_DO_WHILE: {
                    char buf[256];
                    snprintf(buf, 256, "_dowhile_%p:\n", ast);
                    emit(c, buf);
                    do_compile(c, ast->binary.right);
                    do_compile(c, ast->binary.left);
                    emit(c, "    test rax, rax\n");
                    snprintf(buf, 256, "    jnz _dowhile_%p\n", ast);
                    emit(c, buf);
                    break;
                }
                case OP_BREAK:
                    break; // TODO: break

                case OP_STMT_BODY:
                case OP_FUNC_BODY:
                case OP_PROGRAM:
                    stack[--sp] = ast;
                    for(size_t i = 0; i < ast->list.sz; i++)
                        do_compile(c, ast->list.list[i]);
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
                        emit(c, buf);
                        emit(c, "push rbp\n");
                        emit(c, "mov rbp, rsp\n");
                        size_t n_vars = get_n_stack_vars(c, body);
                        if(n_vars > 0) {
                            snprintf(buf, 256, "sub rsp, %lu\n", n_vars * 8);
                            emit(c, buf);
                        }

                        stack[--sp] = body;
                        for(size_t i = 0; i < body->list.sz; i++)
                            do_compile(c, body->list.list[i]);
                        sp++;
                    }
                    break;
                }

                case OP_VAR_PROTO: {
                    struct ast* body = ast->binary.right;
                    if(
                        body && body->binary.right &&
                        stack[sp]->unary.op != OP_PROGRAM
                    ) {
                        enum value v = do_compile(c, body->binary.right);
                        if(v == VAL_PTR) emit(c, "    mov rax, [rax]\n");
                        char buf[256];
                        snprintf(buf, 256,"    mov %s, rax\n",
                            get_replacement(c, stack, sp, ast->binary.left->binary.right->ident.value)
                        );
                        emit(c, buf);
                    }
                    break;
                }
                
                default:
                    break;
            }
    }
    return VAL_LITERAL;
}

void test_scopes(struct ast* ast, struct scope* parent) {
    if(ast == NULL) return;
    struct scope* s = get_symbols(ast, parent);
    printf("Symbol tree in ast\n");
    ast_print_n(ast, 2);
    printf("is\n");
    struct scope* current = s;
    while(current != NULL) {
        printf("%p:\n", current);
        if(current->symbols != NULL) {
            for(size_t i = 0; i < current->symbols->sz; i++) {
                struct symbol* sym = current->symbols->v->data[i];
                if(sym != NULL) printf("    %s: %d\n", (char*)current->symbols->k->data[i], sym->storage);
            }
        }
        current = current->parent;
    }
    printf("\n");
    switch(ast->type) {
        case AST_UNARY:
            test_scopes(ast->unary.next, s);
            break;
        case AST_BINARY:
            test_scopes(ast->binary.left, s);
            test_scopes(ast->binary.right, s);
            break;
        case AST_TERNARY:
            test_scopes(ast->ternary.left, s);
            test_scopes(ast->ternary.center, s);
            test_scopes(ast->ternary.right, s);
            break;
        case AST_LIST:
            for(size_t i = 0; i < ast->list.sz; i++) {
                test_scopes(ast->list.list[i], s);
            }
            break;
        default: break;
    }
}

void compile(struct compiler* c, struct ast* ast) {
    /*
    c->stack_vars = dict_new(0);
    c->args = dict_new(0);
    c->vars = get_idents(c, ast);

    printf("{\n");
    for(size_t i = 0; i < c->vars->sz; i++) {
        struct dict_key* k = c->vars->k->data[i];
        struct dict_val* v = c->vars->v->data[i];
        printf("    %s %p(%s): %s; %s \n",
            k->ident, k->scope_top,
            op_strings[k->scope_top->unary.op],
            v->type,
            v->replacement
        );
    }
    printf("}\n");

    do_compile(c, ast);
    fflush(stdout);

    fprintf(stderr, "\
section .text\n\
global _start\n\
_start:\n\
    call main\n\
    mov rdi, rax\n\
    mov rax, 60\n\
    syscall\n\
\n\
");
    fprintf(stderr, "%s", c->buffer);

    for(size_t i = 0; i < c->vars->sz; i++) {
        struct dict_val* v = c->vars->v->data[i];
        free(v->type);
        free(v->replacement);
    }

    dict_free(c->vars);

    for(size_t i = 0; i < c->stack_vars->sz; i++) free(c->stack_vars->v->data[i]);
    dict_shallow_free(c->stack_vars);

    for(size_t i = 0; i < c->args->sz; i++) free(c->args->v->data[i]);
    dict_shallow_free(c->args);
    */
    test_scopes(ast, NULL);
    fflush(stdout);
}