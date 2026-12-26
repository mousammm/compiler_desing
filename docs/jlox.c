// a tree walk intreperter in c (jlox)
// gcc -o jlox jlox.c
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    TOKEN_LEFT_PAREN, TOKEN_RIGHT_PAREN, TOKEN_LEFT_BRACE, TOKEN_RIGHT_BRACE,
    TOKEN_COMMA, TOKEN_DOT, TOKEN_MINUS, TOKEN_PLUS, TOKEN_SEMICOLON, TOKEN_SLASH, TOKEN_STAR,

    TOKEN_BANG, TOKEN_BANG_EQUAL,
    TOKEN_EQUAL, TOKEN_EQUAL_EQUAL,
    TOKEN_GREATER, TOKEN_GREATER_EQUAL,
    TOKEN_LESS, TOKEN_LESS_EQUAL,

    TOKEN_IDENTIFIER, TOKEN_STRING, TOKEN_NUMBER,

    TOKEN_AND, TOKEN_ELSE, TOKEN_FALSE, TOKEN_IF,
    TOKEN_NIL, TOKEN_OR, TOKEN_PRINT, TOKEN_TRUE, TOKEN_VAR, TOKEN_WHILE,

    TOKEN_EOF
} TokenType;

typedef enum {
    LITERAL_NONE,
    LITERAL_STRING,
    LITERAL_NUMBER
} LiteralKind;

typedef struct {
    TokenType type;
    char *lexeme;
    LiteralKind literal_kind;
    char *string_val;
    double number_val;
    int line;
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

typedef struct {
    const char *source;
    size_t length;
    TokenList tokens;
    size_t start;
    size_t current;
    int line;
    bool had_error;
} Lexer;

static char *copy_range(const char *src, size_t len) {
    char *out = (char *)malloc(len + 1);
    if (!out) { fprintf(stderr, "Out of memory.\n"); exit(EXIT_FAILURE); }
    memcpy(out, src, len);
    out[len] = '\0';
    return out;
}

static void token_list_push(TokenList *list, Token tok) {
    if (list->count >= list->capacity) {
        list->capacity = (list->capacity == 0) ? 256 : list->capacity * 2;
        list->items = (Token *)realloc(list->items, list->capacity * sizeof(*list->items));
        if (!list->items) { fprintf(stderr, "Out of memory.\n"); exit(EXIT_FAILURE); }
    }
    list->items[list->count++] = tok;
}

static void token_list_free(TokenList *list) {
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i].lexeme);
        free(list->items[i].string_val);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

static bool lex_is_end(Lexer *l) { return l->current >= l->length; }
static char lex_advance(Lexer *l) { return l->source[l->current++]; }
static char lex_peek(Lexer *l) { return lex_is_end(l) ? '\0' : l->source[l->current]; }
static char lex_peek_next(Lexer *l) {
    return (l->current + 1 >= l->length) ? '\0' : l->source[l->current + 1];
}
static bool lex_match(Lexer *l, char expected) {
    if (lex_is_end(l) || l->source[l->current] != expected) return false;
    l->current++;
    return true;
}

static void add_token_full(Lexer *l, TokenType type, LiteralKind kind,
                           char *str_val, double num_val) {
    Token tok = {
        .type = type,
        .lexeme = copy_range(l->source + l->start, l->current - l->start),
        .literal_kind = kind,
        .string_val = str_val,
        .number_val = num_val,
        .line = l->line
    };
    token_list_push(&l->tokens, tok);
}

static void add_token(Lexer *l, TokenType type) {
    add_token_full(l, type, LITERAL_NONE, NULL, 0.0);
}

static TokenType keyword_type(const char *s, size_t len) {
    if (len == 2 && memcmp(s, "if", 2) == 0) return TOKEN_IF;
    if (len == 2 && memcmp(s, "or", 2) == 0) return TOKEN_OR;
    if (len == 3 && memcmp(s, "and", 3) == 0) return TOKEN_AND;
    if (len == 3 && memcmp(s, "nil", 3) == 0) return TOKEN_NIL;
    if (len == 3 && memcmp(s, "var", 3) == 0) return TOKEN_VAR;
    if (len == 4 && memcmp(s, "else", 4) == 0) return TOKEN_ELSE;
    if (len == 4 && memcmp(s, "true", 4) == 0) return TOKEN_TRUE;
    if (len == 5 && memcmp(s, "false", 5) == 0) return TOKEN_FALSE;
    if (len == 5 && memcmp(s, "print", 5) == 0) return TOKEN_PRINT;
    if (len == 5 && memcmp(s, "while", 5) == 0) return TOKEN_WHILE;
    return TOKEN_IDENTIFIER;
}

static void scan_string(Lexer *l) {
    while (lex_peek(l) != '"' && !lex_is_end(l)) {
        if (lex_peek(l) == '\n') l->line++;
        lex_advance(l);
    }
    if (lex_is_end(l)) {
        fprintf(stderr, "[line %d] Error: Unterminated string.\n", l->line);
        l->had_error = true;
        return;
    }
    lex_advance(l);
    char *val = copy_range(l->source + l->start + 1, (l->current - l->start) - 2);
    add_token_full(l, TOKEN_STRING, LITERAL_STRING, val, 0.0);
}

static void scan_number(Lexer *l) {
    while (isdigit((unsigned char)lex_peek(l))) lex_advance(l);
    if (lex_peek(l) == '.' && isdigit((unsigned char)lex_peek_next(l))) {
        lex_advance(l);
        while (isdigit((unsigned char)lex_peek(l))) lex_advance(l);
    }
    char *text = copy_range(l->source + l->start, l->current - l->start);
    double num = strtod(text, NULL);
    free(text);
    add_token_full(l, TOKEN_NUMBER, LITERAL_NUMBER, NULL, num);
}

static void scan_identifier(Lexer *l) {
    while (isalnum((unsigned char)lex_peek(l)) || lex_peek(l) == '_') lex_advance(l);
    TokenType t = keyword_type(l->source + l->start, l->current - l->start);
    add_token(l, t);
}

static void scan_token(Lexer *l) {
    char c = lex_advance(l);
    switch (c) {
        case '(': add_token(l, TOKEN_LEFT_PAREN); break;
        case ')': add_token(l, TOKEN_RIGHT_PAREN); break;
        case '{': add_token(l, TOKEN_LEFT_BRACE); break;
        case '}': add_token(l, TOKEN_RIGHT_BRACE); break;
        case ',': add_token(l, TOKEN_COMMA); break;
        case '.': add_token(l, TOKEN_DOT); break;
        case '-': add_token(l, TOKEN_MINUS); break;
        case '+': add_token(l, TOKEN_PLUS); break;
        case ';': add_token(l, TOKEN_SEMICOLON); break;
        case '*': add_token(l, TOKEN_STAR); break;
        case '!': add_token(l, lex_match(l, '=') ? TOKEN_BANG_EQUAL : TOKEN_BANG); break;
        case '=': add_token(l, lex_match(l, '=') ? TOKEN_EQUAL_EQUAL : TOKEN_EQUAL); break;
        case '<': add_token(l, lex_match(l, '=') ? TOKEN_LESS_EQUAL : TOKEN_LESS); break;
        case '>': add_token(l, lex_match(l, '=') ? TOKEN_GREATER_EQUAL : TOKEN_GREATER); break;
        case '/':
            if (lex_match(l, '/')) {
                while (lex_peek(l) != '\n' && !lex_is_end(l)) lex_advance(l);
            } else {
                add_token(l, TOKEN_SLASH);
            }
            break;
        case ' ':
        case '\t':
        case '\r':
            break;
        case '\n':
            l->line++;
            break;
        case '"':
            scan_string(l);
            break;
        default:
            if (isdigit((unsigned char)c)) {
                scan_number(l);
            } else if (isalpha((unsigned char)c) || c == '_') {
                scan_identifier(l);
            } else {
                fprintf(stderr, "[line %d] Error: Unexpected character '%c'.\n", l->line, c);
                l->had_error = true;
            }
    }
}

static void init_lexer(Lexer *l, const char *source) {
    l->source = source;
    l->length = strlen(source);
    l->tokens.items = NULL;
    l->tokens.count = 0;
    l->tokens.capacity = 0;
    l->start = 0;
    l->current = 0;
    l->line = 1;
    l->had_error = false;
}

static void scan_tokens(Lexer *l) {
    while (!lex_is_end(l)) {
        l->start = l->current;
        scan_token(l);
    }
    l->start = l->current;
    add_token(l, TOKEN_EOF);
}

typedef enum {
    EXPR_BINARY,
    EXPR_LOGICAL,
    EXPR_UNARY,
    EXPR_LITERAL,
    EXPR_GROUPING,
    EXPR_VARIABLE,
    EXPR_ASSIGN
} ExprKind;

typedef struct Expr Expr;

struct Expr {
    ExprKind kind;
    union {
        struct { Expr *left; Token *op; Expr *right; } binary;
        struct { Token *op; Expr *right; } unary;
        struct { Token *token; } literal;
        struct { Expr *expression; } grouping;
        struct { Token *name; int distance; } variable;
        struct { Token *name; Expr *value; int distance; } assign;
    } as;
};

typedef enum {
    STMT_EXPR,
    STMT_PRINT,
    STMT_VAR,
    STMT_BLOCK,
    STMT_IF,
    STMT_WHILE
} StmtKind;

typedef struct Stmt Stmt;

typedef struct {
    Stmt **items;
    size_t count;
    size_t capacity;
} StmtList;

struct Stmt {
    StmtKind kind;
    union {
        struct { Expr *expression; } expr;
        struct { Token *name; Expr *initializer; } var;
        struct { StmtList statements; } block;
        struct { Expr *condition; Stmt *then_branch; Stmt *else_branch; } if_stmt;
        struct { Expr *condition; Stmt *body; } while_stmt;
    } as;
};

static Expr *new_expr(ExprKind kind) {
    Expr *e = (Expr *)calloc(1, sizeof(Expr));
    if (!e) { fprintf(stderr, "Out of memory.\n"); exit(EXIT_FAILURE); }
    e->kind = kind;
    return e;
}

static Stmt *new_stmt(StmtKind kind) {
    Stmt *s = (Stmt *)calloc(1, sizeof(Stmt));
    if (!s) { fprintf(stderr, "Out of memory.\n"); exit(EXIT_FAILURE); }
    s->kind = kind;
    return s;
}

static void stmt_list_push(StmtList *list, Stmt *stmt) {
    if (list->count >= list->capacity) {
        list->capacity = (list->capacity == 0) ? 32 : list->capacity * 2;
        list->items = (Stmt **)realloc(list->items, list->capacity * sizeof(*list->items));
        if (!list->items) { fprintf(stderr, "Out of memory.\n"); exit(EXIT_FAILURE); }
    }
    list->items[list->count++] = stmt;
}

static void free_expr(Expr *e) {
    if (!e) return;
    switch (e->kind) {
        case EXPR_BINARY:
        case EXPR_LOGICAL:
            free_expr(e->as.binary.left);
            free_expr(e->as.binary.right);
            break;
        case EXPR_UNARY:
            free_expr(e->as.unary.right);
            break;
        case EXPR_GROUPING:
            free_expr(e->as.grouping.expression);
            break;
        case EXPR_ASSIGN:
            free_expr(e->as.assign.value);
            break;
        case EXPR_LITERAL:
        case EXPR_VARIABLE:
            break;
    }
    free(e);
}

static void free_stmt(Stmt *s) {
    if (!s) return;
    switch (s->kind) {
        case STMT_EXPR:
        case STMT_PRINT:
            free_expr(s->as.expr.expression);
            break;
        case STMT_VAR:
            free_expr(s->as.var.initializer);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < s->as.block.statements.count; i++) {
                free_stmt(s->as.block.statements.items[i]);
            }
            free(s->as.block.statements.items);
            break;
        case STMT_IF:
            free_expr(s->as.if_stmt.condition);
            free_stmt(s->as.if_stmt.then_branch);
            free_stmt(s->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            free_expr(s->as.while_stmt.condition);
            free_stmt(s->as.while_stmt.body);
            break;
    }
    free(s);
}

typedef struct {
    TokenList *tokens;
    size_t current;
    bool had_error;
} Parser;

static Token *p_peek(Parser *p) { return &p->tokens->items[p->current]; }
static Token *p_prev(Parser *p) { return &p->tokens->items[p->current - 1]; }
static bool p_is_end(Parser *p) { return p_peek(p)->type == TOKEN_EOF; }
static bool p_check(Parser *p, TokenType t) { return !p_is_end(p) && p_peek(p)->type == t; }

static Token *p_advance(Parser *p) {
    if (!p_is_end(p)) p->current++;
    return p_prev(p);
}

static bool p_match(Parser *p, TokenType t) {
    if (!p_check(p, t)) return false;
    p_advance(p);
    return true;
}

static Token *p_consume(Parser *p, TokenType t, const char *msg) {
    if (p_check(p, t)) return p_advance(p);
    fprintf(stderr, "[line %d] Parse error: %s\n", p_peek(p)->line, msg);
    p->had_error = true;
    return p_peek(p);
}

static Expr *parse_expression(Parser *p);
static Stmt *parse_declaration(Parser *p);
static Stmt *parse_statement(Parser *p);

static Expr *parse_primary(Parser *p) {
    if (p_match(p, TOKEN_FALSE) || p_match(p, TOKEN_TRUE) ||
        p_match(p, TOKEN_NIL) || p_match(p, TOKEN_NUMBER) ||
        p_match(p, TOKEN_STRING)) {
        Expr *e = new_expr(EXPR_LITERAL);
        e->as.literal.token = p_prev(p);
        return e;
    }
    if (p_match(p, TOKEN_IDENTIFIER)) {
        Expr *e = new_expr(EXPR_VARIABLE);
        e->as.variable.name = p_prev(p);
        e->as.variable.distance = -1;
        return e;
    }
    if (p_match(p, TOKEN_LEFT_PAREN)) {
        Expr *inner = parse_expression(p);
        p_consume(p, TOKEN_RIGHT_PAREN, "Expected ')' after expression.");
        Expr *e = new_expr(EXPR_GROUPING);
        e->as.grouping.expression = inner;
        return e;
    }
    fprintf(stderr, "[line %d] Parse error: Expected expression near '%s'.\n",
            p_peek(p)->line, p_peek(p)->lexeme);
    p->had_error = true;
    p_advance(p);
    return NULL;
}

static Expr *parse_unary(Parser *p) {
    if (p_match(p, TOKEN_BANG) || p_match(p, TOKEN_MINUS)) {
        Token *op = p_prev(p);
        Expr *right = parse_unary(p);
        Expr *e = new_expr(EXPR_UNARY);
        e->as.unary.op = op;
        e->as.unary.right = right;
        return e;
    }
    return parse_primary(p);
}

static Expr *parse_factor(Parser *p) {
    Expr *left = parse_unary(p);
    while (p_match(p, TOKEN_SLASH) || p_match(p, TOKEN_STAR)) {
        Token *op = p_prev(p);
        Expr *right = parse_unary(p);
        Expr *e = new_expr(EXPR_BINARY);
        e->as.binary.left = left;
        e->as.binary.op = op;
        e->as.binary.right = right;
        left = e;
    }
    return left;
}

static Expr *parse_term(Parser *p) {
    Expr *left = parse_factor(p);
    while (p_match(p, TOKEN_MINUS) || p_match(p, TOKEN_PLUS)) {
        Token *op = p_prev(p);
        Expr *right = parse_factor(p);
        Expr *e = new_expr(EXPR_BINARY);
        e->as.binary.left = left;
        e->as.binary.op = op;
        e->as.binary.right = right;
        left = e;
    }
    return left;
}

static Expr *parse_comparison(Parser *p) {
    Expr *left = parse_term(p);
    while (p_match(p, TOKEN_GREATER) || p_match(p, TOKEN_GREATER_EQUAL) ||
           p_match(p, TOKEN_LESS) || p_match(p, TOKEN_LESS_EQUAL)) {
        Token *op = p_prev(p);
        Expr *right = parse_term(p);
        Expr *e = new_expr(EXPR_BINARY);
        e->as.binary.left = left;
        e->as.binary.op = op;
        e->as.binary.right = right;
        left = e;
    }
    return left;
}

static Expr *parse_equality(Parser *p) {
    Expr *left = parse_comparison(p);
    while (p_match(p, TOKEN_BANG_EQUAL) || p_match(p, TOKEN_EQUAL_EQUAL)) {
        Token *op = p_prev(p);
        Expr *right = parse_comparison(p);
        Expr *e = new_expr(EXPR_BINARY);
        e->as.binary.left = left;
        e->as.binary.op = op;
        e->as.binary.right = right;
        left = e;
    }
    return left;
}

static Expr *parse_and(Parser *p) {
    Expr *left = parse_equality(p);
    while (p_match(p, TOKEN_AND)) {
        Token *op = p_prev(p);
        Expr *right = parse_equality(p);
        Expr *e = new_expr(EXPR_LOGICAL);
        e->as.binary.left = left;
        e->as.binary.op = op;
        e->as.binary.right = right;
        left = e;
    }
    return left;
}

static Expr *parse_or(Parser *p) {
    Expr *left = parse_and(p);
    while (p_match(p, TOKEN_OR)) {
        Token *op = p_prev(p);
        Expr *right = parse_and(p);
        Expr *e = new_expr(EXPR_LOGICAL);
        e->as.binary.left = left;
        e->as.binary.op = op;
        e->as.binary.right = right;
        left = e;
    }
    return left;
}

static Expr *parse_assignment(Parser *p) {
    Expr *expr = parse_or(p);
    if (p_match(p, TOKEN_EQUAL)) {
        Token *eq = p_prev(p);
        Expr *value = parse_assignment(p);
        if (expr && expr->kind == EXPR_VARIABLE) {
            Token *name = expr->as.variable.name;
            free(expr);
            Expr *assign = new_expr(EXPR_ASSIGN);
            assign->as.assign.name = name;
            assign->as.assign.value = value;
            assign->as.assign.distance = -1;
            return assign;
        }
        fprintf(stderr, "[line %d] Parse error: Invalid assignment target.\n", eq->line);
        p->had_error = true;
        free_expr(value);
    }
    return expr;
}

static Expr *parse_expression(Parser *p) {
    return parse_assignment(p);
}

static Stmt *parse_block(Parser *p) {
    Stmt *s = new_stmt(STMT_BLOCK);
    while (!p_check(p, TOKEN_RIGHT_BRACE) && !p_is_end(p)) {
        Stmt *decl = parse_declaration(p);
        if (decl) stmt_list_push(&s->as.block.statements, decl);
    }
    p_consume(p, TOKEN_RIGHT_BRACE, "Expected '}' after block.");
    return s;
}

static Stmt *parse_statement(Parser *p) {
    if (p_match(p, TOKEN_PRINT)) {
        Expr *val = parse_expression(p);
        p_consume(p, TOKEN_SEMICOLON, "Expected ';' after value.");
        Stmt *s = new_stmt(STMT_PRINT);
        s->as.expr.expression = val;
        return s;
    }
    if (p_match(p, TOKEN_LEFT_BRACE)) {
        return parse_block(p);
    }
    if (p_match(p, TOKEN_IF)) {
        p_consume(p, TOKEN_LEFT_PAREN, "Expected '(' after 'if'.");
        Expr *cond = parse_expression(p);
        p_consume(p, TOKEN_RIGHT_PAREN, "Expected ')' after if condition.");
        Stmt *then_b = parse_statement(p);
        Stmt *else_b = p_match(p, TOKEN_ELSE) ? parse_statement(p) : NULL;
        Stmt *s = new_stmt(STMT_IF);
        s->as.if_stmt.condition = cond;
        s->as.if_stmt.then_branch = then_b;
        s->as.if_stmt.else_branch = else_b;
        return s;
    }
    if (p_match(p, TOKEN_WHILE)) {
        p_consume(p, TOKEN_LEFT_PAREN, "Expected '(' after 'while'.");
        Expr *cond = parse_expression(p);
        p_consume(p, TOKEN_RIGHT_PAREN, "Expected ')' after while condition.");
        Stmt *body = parse_statement(p);
        Stmt *s = new_stmt(STMT_WHILE);
        s->as.while_stmt.condition = cond;
        s->as.while_stmt.body = body;
        return s;
    }
    Expr *expr = parse_expression(p);
    p_consume(p, TOKEN_SEMICOLON, "Expected ';' after expression.");
    Stmt *s = new_stmt(STMT_EXPR);
    s->as.expr.expression = expr;
    return s;
}

static Stmt *parse_declaration(Parser *p) {
    if (p_match(p, TOKEN_VAR)) {
        Token *name = p_consume(p, TOKEN_IDENTIFIER, "Expected variable name.");
        Expr *init = p_match(p, TOKEN_EQUAL) ? parse_expression(p) : NULL;
        p_consume(p, TOKEN_SEMICOLON, "Expected ';' after variable declaration.");
        Stmt *s = new_stmt(STMT_VAR);
        s->as.var.name = name;
        s->as.var.initializer = init;
        return s;
    }
    return parse_statement(p);
}

static StmtList parse_program(TokenList *tokens, bool *had_error) {
    Parser p = { .tokens = tokens, .current = 0, .had_error = false };
    StmtList out = { 0 };
    while (!p_is_end(&p)) {
        Stmt *s = parse_declaration(&p);
        if (s) stmt_list_push(&out, s);
    }
    *had_error = p.had_error;
    return out;
}

typedef struct {
    const char *name;
    bool defined;
} ScopeEntry;

typedef struct Scope {
    ScopeEntry *entries;
    size_t count;
    size_t capacity;
    struct Scope *parent;
} Scope;

typedef struct {
    Scope *current;
    bool had_error;
} Resolver;

static void begin_scope(Resolver *r) {
    Scope *s = (Scope *)calloc(1, sizeof(Scope));
    s->parent = r->current;
    r->current = s;
}

static void end_scope(Resolver *r) {
    Scope *s = r->current;
    r->current = s->parent;
    free(s->entries);
    free(s);
}

static void scope_declare(Resolver *r, Token *name) {
    if (!r->current) return;
    Scope *s = r->current;
    for (size_t i = 0; i < s->count; i++) {
        if (strcmp(s->entries[i].name, name->lexeme) == 0) {
            fprintf(stderr, "[line %d] Resolve error: Variable '%s' already declared in this scope.\n",
                    name->line, name->lexeme);
            r->had_error = true;
            return;
        }
    }
    if (s->count >= s->capacity) {
        s->capacity = (s->capacity == 0) ? 16 : s->capacity * 2;
        s->entries = (ScopeEntry *)realloc(s->entries, s->capacity * sizeof(*s->entries));
    }
    s->entries[s->count++] = (ScopeEntry){ .name = name->lexeme, .defined = false };
}

static void scope_define(Resolver *r, Token *name) {
    if (!r->current) return;
    Scope *s = r->current;
    for (size_t i = 0; i < s->count; i++) {
        if (strcmp(s->entries[i].name, name->lexeme) == 0) {
            s->entries[i].defined = true;
            return;
        }
    }
}

static int resolve_local(Resolver *r, Token *name) {
    int depth = 0;
    for (Scope *s = r->current; s != NULL; s = s->parent, depth++) {
        for (size_t i = 0; i < s->count; i++) {
            if (strcmp(s->entries[i].name, name->lexeme) == 0) {
                return depth;
            }
        }
    }
    return -1;
}

static void resolve_expr(Resolver *r, Expr *e) {
    if (!e) return;
    switch (e->kind) {
        case EXPR_BINARY:
        case EXPR_LOGICAL:
            resolve_expr(r, e->as.binary.left);
            resolve_expr(r, e->as.binary.right);
            break;
        case EXPR_UNARY:
            resolve_expr(r, e->as.unary.right);
            break;
        case EXPR_GROUPING:
            resolve_expr(r, e->as.grouping.expression);
            break;
        case EXPR_VARIABLE:
            if (r->current) {
                for (size_t i = 0; i < r->current->count; i++) {
                    if (strcmp(r->current->entries[i].name, e->as.variable.name->lexeme) == 0 &&
                        !r->current->entries[i].defined) {
                        fprintf(stderr, "[line %d] Resolve error: Can't read local variable in its own initializer.\n",
                                e->as.variable.name->line);
                        r->had_error = true;
                    }
                }
            }
            e->as.variable.distance = resolve_local(r, e->as.variable.name);
            break;
        case EXPR_ASSIGN:
            resolve_expr(r, e->as.assign.value);
            e->as.assign.distance = resolve_local(r, e->as.assign.name);
            break;
        case EXPR_LITERAL:
            break;
    }
}

static void resolve_stmt(Resolver *r, Stmt *s) {
    if (!s) return;
    switch (s->kind) {
        case STMT_EXPR:
        case STMT_PRINT:
            resolve_expr(r, s->as.expr.expression);
            break;
        case STMT_VAR:
            scope_declare(r, s->as.var.name);
            if (s->as.var.initializer) resolve_expr(r, s->as.var.initializer);
            scope_define(r, s->as.var.name);
            break;
        case STMT_BLOCK:
            begin_scope(r);
            for (size_t i = 0; i < s->as.block.statements.count; i++) {
                resolve_stmt(r, s->as.block.statements.items[i]);
            }
            end_scope(r);
            break;
        case STMT_IF:
            resolve_expr(r, s->as.if_stmt.condition);
            resolve_stmt(r, s->as.if_stmt.then_branch);
            if (s->as.if_stmt.else_branch) resolve_stmt(r, s->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            resolve_expr(r, s->as.while_stmt.condition);
            resolve_stmt(r, s->as.while_stmt.body);
            break;
    }
}

typedef enum {
    VAL_NIL,
    VAL_BOOL,
    VAL_NUMBER,
    VAL_STRING
} ValueKind;

typedef struct {
    ValueKind kind;
    union {
        bool boolean;
        double number;
        char *string;
    } as;
} Value;

static Value val_nil(void) { return (Value){ .kind = VAL_NIL }; }
static Value val_bool(bool b) { return (Value){ .kind = VAL_BOOL, .as.boolean = b }; }
static Value val_number(double n) { return (Value){ .kind = VAL_NUMBER, .as.number = n }; }
static Value val_string(const char *s) {
    return (Value){ .kind = VAL_STRING, .as.string = copy_range(s, strlen(s)) };
}

static Value val_clone(Value v) {
    if (v.kind == VAL_STRING) return val_string(v.as.string);
    return v;
}

static void val_free(Value v) {
    if (v.kind == VAL_STRING) free(v.as.string);
}

static bool is_truthy(Value v) {
    if (v.kind == VAL_NIL) return false;
    if (v.kind == VAL_BOOL) return v.as.boolean;
    return true;
}

static bool values_equal(Value a, Value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        case VAL_NIL: return true;
        case VAL_BOOL: return a.as.boolean == b.as.boolean;
        case VAL_NUMBER: return a.as.number == b.as.number;
        case VAL_STRING: return strcmp(a.as.string, b.as.string) == 0;
    }
    return false;
}

static void print_value(Value v) {
    switch (v.kind) {
        case VAL_NIL: printf("nil\n"); break;
        case VAL_BOOL: printf("%s\n", v.as.boolean ? "true" : "false"); break;
        case VAL_NUMBER: printf("%.15g\n", v.as.number); break;
        case VAL_STRING: printf("%s\n", v.as.string); break;
    }
}

typedef struct {
    char *name;
    Value value;
} Binding;

typedef struct Env {
    Binding *items;
    size_t count;
    size_t capacity;
    struct Env *parent;
} Env;

static Env *env_new(Env *parent) {
    Env *e = (Env *)calloc(1, sizeof(Env));
    e->parent = parent;
    return e;
}

static void env_free(Env *e) {
    for (size_t i = 0; i < e->count; i++) {
        free(e->items[i].name);
        val_free(e->items[i].value);
    }
    free(e->items);
    free(e);
}

static Env *env_ancestor(Env *env, int distance) {
    for (int i = 0; i < distance && env; i++) env = env->parent;
    return env;
}

static void env_define(Env *env, const char *name, Value val) {
    for (size_t i = 0; i < env->count; i++) {
        if (strcmp(env->items[i].name, name) == 0) {
            val_free(env->items[i].value);
            env->items[i].value = val_clone(val);
            return;
        }
    }
    if (env->count >= env->capacity) {
        env->capacity = (env->capacity == 0) ? 16 : env->capacity * 2;
        env->items = (Binding *)realloc(env->items, env->capacity * sizeof(*env->items));
    }
    env->items[env->count++] = (Binding){
        .name = copy_range(name, strlen(name)),
        .value = val_clone(val)
    };
}

static bool env_get_in(Env *env, const char *name, Value *out) {
    for (size_t i = 0; i < env->count; i++) {
        if (strcmp(env->items[i].name, name) == 0) {
            *out = val_clone(env->items[i].value);
            return true;
        }
    }
    return false;
}

static bool env_assign_in(Env *env, const char *name, Value val) {
    for (size_t i = 0; i < env->count; i++) {
        if (strcmp(env->items[i].name, name) == 0) {
            val_free(env->items[i].value);
            env->items[i].value = val_clone(val);
            return true;
        }
    }
    return false;
}

typedef struct {
    Env *globals;
    Env *env;
    bool had_runtime_error;
} Interpreter;

static void runtime_error(Interpreter *vm, int line, const char *msg) {
    fprintf(stderr, "[line %d] Runtime error: %s\n", line, msg);
    vm->had_runtime_error = true;
}

static Value eval_expr(Interpreter *vm, Expr *e) {
    if (!e || vm->had_runtime_error) return val_nil();

    switch (e->kind) {
        case EXPR_LITERAL: {
            Token *t = e->as.literal.token;
            if (t->type == TOKEN_NIL) return val_nil();
            if (t->type == TOKEN_TRUE) return val_bool(true);
            if (t->type == TOKEN_FALSE) return val_bool(false);
            if (t->type == TOKEN_NUMBER) return val_number(t->number_val);
            if (t->type == TOKEN_STRING) return val_string(t->string_val);
            return val_nil();
        }
        case EXPR_GROUPING:
            return eval_expr(vm, e->as.grouping.expression);

        case EXPR_UNARY: {
            Value right = eval_expr(vm, e->as.unary.right);
            if (e->as.unary.op->type == TOKEN_BANG) {
                bool res = !is_truthy(right);
                val_free(right);
                return val_bool(res);
            }
            if (right.kind != VAL_NUMBER) {
                val_free(right);
                runtime_error(vm, e->as.unary.op->line, "Operand must be a number.");
                return val_nil();
            }
            return val_number(-right.as.number);
        }
        case EXPR_LOGICAL: {
            Value left = eval_expr(vm, e->as.binary.left);
            if (e->as.binary.op->type == TOKEN_OR) {
                if (is_truthy(left)) return left;
            } else {
                if (!is_truthy(left)) return left;
            }
            val_free(left);
            return eval_expr(vm, e->as.binary.right);
        }
        case EXPR_BINARY: {
            Value left = eval_expr(vm, e->as.binary.left);
            Value right = eval_expr(vm, e->as.binary.right);
            Token *op = e->as.binary.op;
            Value res = val_nil();

            if (op->type == TOKEN_EQUAL_EQUAL) {
                res = val_bool(values_equal(left, right));
            } else if (op->type == TOKEN_BANG_EQUAL) {
                res = val_bool(!values_equal(left, right));
            } else if (op->type == TOKEN_PLUS && left.kind == VAL_STRING && right.kind == VAL_STRING) {
                size_t l1 = strlen(left.as.string), l2 = strlen(right.as.string);
                char *buf = (char *)malloc(l1 + l2 + 1);
                memcpy(buf, left.as.string, l1);
                memcpy(buf + l1, right.as.string, l2 + 1);
                res = (Value){ .kind = VAL_STRING, .as.string = buf };
            } else if (left.kind == VAL_NUMBER && right.kind == VAL_NUMBER) {
                switch (op->type) {
                    case TOKEN_PLUS: res = val_number(left.as.number + right.as.number); break;
                    case TOKEN_MINUS: res = val_number(left.as.number - right.as.number); break;
                    case TOKEN_STAR: res = val_number(left.as.number * right.as.number); break;
                    case TOKEN_SLASH: res = val_number(left.as.number / right.as.number); break;
                    case TOKEN_GREATER: res = val_bool(left.as.number > right.as.number); break;
                    case TOKEN_GREATER_EQUAL: res = val_bool(left.as.number >= right.as.number); break;
                    case TOKEN_LESS: res = val_bool(left.as.number < right.as.number); break;
                    case TOKEN_LESS_EQUAL: res = val_bool(left.as.number <= right.as.number); break;
                    default: break;
                }
            } else {
                runtime_error(vm, op->line, "Invalid operand types for binary operator.");
            }
            val_free(left);
            val_free(right);
            return res;
        }
        case EXPR_VARIABLE: {
            Value out = val_nil();
            Env *target = (e->as.variable.distance >= 0)
                ? env_ancestor(vm->env, e->as.variable.distance)
                : vm->globals;
            if (!env_get_in(target, e->as.variable.name->lexeme, &out)) {
                runtime_error(vm, e->as.variable.name->line, "Undefined variable.");
            }
            return out;
        }
        case EXPR_ASSIGN: {
            Value val = eval_expr(vm, e->as.assign.value);
            Env *target = (e->as.assign.distance >= 0)
                ? env_ancestor(vm->env, e->as.assign.distance)
                : vm->globals;
            if (!env_assign_in(target, e->as.assign.name->lexeme, val)) {
                runtime_error(vm, e->as.assign.name->line, "Undefined variable.");
            }
            return val;
        }
    }
    return val_nil();
}

static void exec_stmt(Interpreter *vm, Stmt *s) {
    if (!s || vm->had_runtime_error) return;
    switch (s->kind) {
        case STMT_EXPR: {
            Value v = eval_expr(vm, s->as.expr.expression);
            val_free(v);
            break;
        }
        case STMT_PRINT: {
            Value v = eval_expr(vm, s->as.expr.expression);
            if (!vm->had_runtime_error) print_value(v);
            val_free(v);
            break;
        }
        case STMT_VAR: {
            Value v = s->as.var.initializer ? eval_expr(vm, s->as.var.initializer) : val_nil();
            env_define(vm->env, s->as.var.name->lexeme, v);
            val_free(v);
            break;
        }
        case STMT_BLOCK: {
            Env *prev = vm->env;
            vm->env = env_new(prev);
            for (size_t i = 0; i < s->as.block.statements.count; i++) {
                exec_stmt(vm, s->as.block.statements.items[i]);
                if (vm->had_runtime_error) break;
            }
            Env *done = vm->env;
            vm->env = prev;
            env_free(done);
            break;
        }
        case STMT_IF: {
            Value cond = eval_expr(vm, s->as.if_stmt.condition);
            bool take_then = is_truthy(cond);
            val_free(cond);
            if (take_then) exec_stmt(vm, s->as.if_stmt.then_branch);
            else if (s->as.if_stmt.else_branch) exec_stmt(vm, s->as.if_stmt.else_branch);
            break;
        }
        case STMT_WHILE: {
            for (;;) {
                Value cond = eval_expr(vm, s->as.while_stmt.condition);
                bool keep_going = is_truthy(cond) && !vm->had_runtime_error;
                val_free(cond);
                if (!keep_going) break;
                exec_stmt(vm, s->as.while_stmt.body);
            }
            break;
        }
    }
}

static void interpret(Interpreter *vm, const char *source) {
    Lexer lexer;
    init_lexer(&lexer, source);
    scan_tokens(&lexer);
    bool parse_err = false;
    StmtList program = parse_program(&lexer.tokens, &parse_err);
    Resolver resolver = { .current = NULL, .had_error = false };
    if (!lexer.had_error && !parse_err) {
        for (size_t i = 0; i < program.count; i++) {
            resolve_stmt(&resolver, program.items[i]);
        }
    }
    if (!lexer.had_error && !parse_err && !resolver.had_error) {
        vm->had_runtime_error = false;
        for (size_t i = 0; i < program.count; i++) {
            exec_stmt(vm, program.items[i]);
        }
    }

    for (size_t i = 0; i < program.count; i++) free_stmt(program.items[i]);
    free(program.items);
    token_list_free(&lexer.tokens);
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "Failed to open '%s'.\n", path); exit(EXIT_FAILURE); }
    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    rewind(f);
    char *buffer = (char *)malloc((size_t)file_size + 1);
    size_t bytes_read = fread(buffer, 1, (size_t)file_size, f);
    buffer[bytes_read] = '\0';
    fclose(f);
    return buffer;
}

int main(int argc, char **argv) {
    Env *globals = env_new(NULL);
    Interpreter vm = { .globals = globals, .env = globals, .had_runtime_error = false };

    switch (argc) {
    case 1:
        char line[1024];
        for (;;) {
            printf("(repl) ");
            fflush(stdout);
            if (!fgets(line, sizeof(line), stdin)) { printf("\n"); break; }
            interpret(&vm, line);
        }
        break;

    case 2:
        char *src = read_file(argv[1]);
        interpret(&vm, src);
        free(src);
        break;
    
    default:
        fprintf(stderr, "Usage: %s [path/to/file]\n", argv[0]);
        env_free(globals);
        return EXIT_FAILURE;
    }

    env_free(globals);
    return EXIT_SUCCESS;
}
