#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    EXPR_NUM,
    EXPR_SYM,
    EXPR_PAIR,
    EXPR_NIL
} ExprKind;

typedef struct Expr Expr;

// tag-union AST for S-expression
struct Expr {
    ExprKind kind;
    union {
        long num;
        const char *sym;
        struct { Expr *car, *cdr; } pair;
    } as;
};

Expr *num(long n)
{
    Expr *v = malloc(sizeof(Expr));
    v->kind = EXPR_NUM;
    v->as.num = n;
    return v;
}

Expr *sym(const char *sym)
{
    Expr *v = malloc(sizeof(Expr));
    v->kind = EXPR_SYM;
    v->as.sym = strdup(sym);
    return v;
}

Expr *cons(Expr *car, Expr *cdr)
{
    Expr *v = malloc(sizeof(Expr));
    v->kind = EXPR_PAIR;
    v->as.pair.car = car;
    v->as.pair.cdr = cdr;
    return v;
}

Expr *nil(void)
{
   static Expr nil = { .kind = EXPR_NIL };
   return &nil;
}

int main()
{
    // (+ 10) => (+ . (10 . nil))
    Expr *list = cons(sym("+"), cons(num(10), nil())); asm("int3");

    printf("Hello world\n");
}
