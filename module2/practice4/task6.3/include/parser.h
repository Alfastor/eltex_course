#ifndef PARSER_H
#define PARSER_H

#include "plugin_manager.h"
#include "tokenizer.h"

typedef enum {
    AST_NUMBER,
    AST_OPERATION
} ASTNodeKind;

typedef struct ASTNode {
    ASTNodeKind kind;
    double value;
    char operator_symbol;
    struct ASTNode *left;
    struct ASTNode *right;
} ASTNode;

ASTNode *parse_expression(Token *tokens, const PluginManager *plugins);
void free_tree(ASTNode *node);

#endif
