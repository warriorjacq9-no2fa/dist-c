#include "../frontend/ast.h"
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

static struct dict* stack_vars;

size_t alloc_stack_var(struct ast* ast) {
    if(ast->unary.op != OP_FUNC_BODY)
        c_error(ast, "Internal error: alloc_stack_var");

    if(stack_vars == NULL) stack_vars = dict_new(0);
    size_t* s = dict_get(stack_vars, ast, sizeof(struct ast));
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
        stack_vars = dict_append(stack_vars, append);
        return *val;
    }
}

size_t get_n_stack_vars(struct ast* ast) {
    size_t* s = dict_get(stack_vars, ast, sizeof(struct ast));
    if(s) return *s / 8;
    else return 0;
}


static struct dict* args;

size_t alloc_arg(struct ast* ast) {
    if(ast->unary.op != OP_FUNC_BODY)
        c_error(ast, "Internal error: alloc_arg");
    if(args == NULL) args = dict_new(0);
    size_t* s = dict_get(args, ast, sizeof(struct ast));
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
        args = dict_append(args, append);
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
    char buf[256];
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
            snprintf(buf, 256, 
                "[rbp + %lu]",
                alloc_arg(stack[sp])
            );
            v->replacement = strdup(buf);

            dict->v->data[0] = v;

            dict->sz = 1;
            break;
        }
        case OP_VAR: {
            dict = dict_new(1);

            struct ast* proto = ast->binary.left;

            char* var_name = proto->binary.right->ident.value;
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
            v->type = strdup(proto->binary.left->unary.next->ident.value);
            if(k->scope_top->unary.op == OP_PROGRAM) {
                snprintf(buf, 256, 
                    "[rel %s]",
                    var_name
                );
                v->replacement = strdup(buf);
                if(ast->binary.right) {
                    snprintf(buf, 256,
                        "%s: dq %d\n", var_name,
                        static_eval(ast->binary.right->binary.right)
                    );
                } else {
                    snprintf(buf, 256,
                        "%s: dq 0\n", var_name
                    );
                }
                emit(buf);
            } else {
                size_t i = sp;
                while(i < 128 && stack[i]->unary.op != OP_FUNC_BODY) i++;
                if(i == 128) c_error(ast, "Internal error: get_idents\n");

                snprintf(buf, 256, 
                    "[rbp - %lu]",
                    alloc_stack_var(stack[i])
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
            snprintf(buf, 256, 
                "[rel %s]",
                func_name
            );
            v->replacement = strdup(buf);

            dict->v->data[0] = v;

            dict->sz = 1;

            stack[--sp] = ast->ternary.right;
            struct dict* a = get_idents(ast->ternary.left);
            if(a && a->sz > 0) dict = dict_append(dict, a);
            else dict_free(a);

            struct dict* b = get_idents(ast->ternary.center);
            if(b && b->sz > 0) dict = dict_append(dict, b);
            else dict_free(b);

            struct dict* c = get_idents(ast->ternary.right);
            if(c && c->sz > 0) dict = dict_append(dict, c);
            else dict_free(c);
            sp++;

            break;
        }

        case OP_IF:
        case OP_FOR_CLAUSE:
        // Ternary
            dict = dict_new(0);
            stack[--sp] = ast;
            struct dict* a = get_idents(ast->ternary.left);
            if(a && a->sz > 0) dict = dict_append(dict, a);
            else dict_free(a);

            struct dict* b = get_idents(ast->ternary.center);
            if(b && b->sz > 0) dict = dict_append(dict, b);
            else dict_free(b);

            struct dict* c = get_idents(ast->ternary.right);
            if(c && c->sz > 0) dict = dict_append(dict, c);
            else dict_free(c);
            sp++;
            break;

        case OP_WHILE:
        case OP_SWITCH:
        case OP_FOR:
        case OP_DO_WHILE:
        // Binary
            dict = dict_new(0);
            struct dict* d = get_idents(ast->binary.left);
            if(d && d->sz > 0) dict = dict_append(dict, d);
            else dict_free(d);

            struct dict* e = get_idents(ast->binary.right);
            if(e && e->sz > 0) dict = dict_append(dict, e);
            else dict_free(e);
            break;
        
        case OP_ARG_LIST:
        // List no-push
            dict = dict_new(0);
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct dict* a = get_idents(ast->list.list[i]);
                if(a && a->sz > 0) dict = dict_append(dict, a);
                else dict_free(a);
            }
            break;

        case OP_SWITCH_BODY:
        case OP_STMT_BODY:
        case OP_FUNC_BODY:
        case OP_PROGRAM:
        // List
            stack[--sp] = ast;
            dict = dict_new(0);
            for(size_t i = 0; i < ast->list.sz; i++) {
                struct dict* a = get_idents(ast->list.list[i]);
                if(a && a->sz > 0) dict = dict_append(dict, a);
                else dict_free(a);
            }
            sp++;
            break;

        default: break;
    }
    return dict;
}

char* get_replacement(struct ast** stack, size_t sp, char* ident) {
    struct dict_key* k = malloc(sizeof(struct dict_key) +
        strlen(ident) + 1
    );
    k->scope_top = stack[sp];
    strcpy(k->ident, ident);
    struct dict_val* v = dict_get(vars, k,
        sizeof(struct dict_key) + strlen(ident) + 1
    );
    size_t i = sp;
    while(i < 128 && !(v && v->replacement)) {
        k->scope_top = stack[i];
        v = dict_get(vars, k,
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
    return v->replacement;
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
            char* replacement = get_replacement(stack, sp, ast->ident.value);
            char buf[256];
            if(replacement) {
                snprintf(buf, 256, "    lea rax, %s\n", replacement);
                emit(buf);
            } else {
                snprintf(buf, 256, "Symbol %s not defined", ast->ident.value);
                c_error(ast, buf);
            }
            return VAL_PTR;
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
                    emit("    push rax\n");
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
                    break; // TODO: ref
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
                    if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                    emit("    pop rcx\n");
                    emit("    mul rcx\n");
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
                    emit("    pop rbx\n");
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
                        size_t n_vars = get_n_stack_vars(body);
                        if(n_vars > 0) {
                            snprintf(buf, 256, "sub rsp, %lu\n", n_vars * 8);
                            emit(buf);
                        }

                        stack[--sp] = body;
                        for(size_t i = 0; i < body->list.sz; i++)
                            do_compile(body->list.list[i]);
                        sp++;
                    }
                    break;
                }

                case OP_VAR: {
                    struct ast* body = ast->binary.right;
                    if(
                        body && body->binary.right &&
                        stack[sp]->unary.op != OP_PROGRAM
                    ) {
                        enum value v = do_compile(body->binary.right);
                        if(v == VAL_PTR) emit("    mov rax, [rax]\n");
                        char buf[256];
                        snprintf(buf, 256,"    mov %s, rax\n",
                            get_replacement(stack, sp, ast->binary.left->binary.right->ident.value)
                        );
                        emit(buf);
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
        printf("    %s %p(%s): %s; %s \n",
            k->ident, k->scope_top,
            op_strings[k->scope_top->unary.op],
            v->type,
            v->replacement
        );
    }
    printf("}\n");

    do_compile(ast);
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
    fprintf(stderr, "%s", buffer);

    for(size_t i = 0; i < vars->sz; i++) {
        struct dict_val* v = vars->v->data[i];
        free(v->type);
        free(v->replacement);
    }

    dict_free(vars);
}