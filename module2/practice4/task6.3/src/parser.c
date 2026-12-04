#include "parser.h"

#include <stdlib.h>

static ASTNode *parse_expression_bp(Token **token_ptr,
                                    const PluginManager *plugins,
                                    int min_precedence);
static ASTNode *parse_primary(Token **token_ptr,
                              const PluginManager *plugins);

static ASTNode *create_number_node(double value)
{
    ASTNode *node = malloc(sizeof(*node));
    if (node == NULL) {
        return NULL;
    }

    node->kind = AST_NUMBER;
    node->value = value;
    node->operator_symbol = '\0';
    node->left = NULL;
    node->right = NULL;
    return node;
}

static ASTNode *create_operation_node(char operator_symbol,
                                      ASTNode *left,
                                      ASTNode *right)
{
    ASTNode *node = malloc(sizeof(*node));
    if (node == NULL) {
        free_tree(left);
        free_tree(right);
        return NULL;
    }

    node->kind = AST_OPERATION;
    node->value = 0.0;
    node->operator_symbol = operator_symbol;
    node->left = left;
    node->right = right;
    return node;
}

static ASTNode *parse_primary(Token **token_ptr,
                              const PluginManager *plugins)
{
    Token *current = *token_ptr;

    if (current->type == TOKEN_NUMBER) {
        ++(*token_ptr);
        return create_number_node(current->value);
    }

    if (current->type == TOKEN_LPAREN) {
        ASTNode *node;
        ++(*token_ptr);
        node = parse_expression_bp(token_ptr, plugins, 1);
        if (node == NULL) {
            return NULL;
        }
        if ((*token_ptr)->type != TOKEN_RPAREN) {
            free_tree(node);
            return NULL;
        }
        ++(*token_ptr);
        return node;
    }

    return NULL;
}

/* Pratt parser: precedence and associativity come from plugin manifests. */
static ASTNode *parse_expression_bp(Token **token_ptr,
                                    const PluginManager *plugins,
                                    int min_precedence)
{
    ASTNode *left = parse_primary(token_ptr, plugins);

    if (left == NULL) {
        return NULL;
    }

    while ((*token_ptr)->type == TOKEN_OPERATOR) {
        char operator_symbol = (*token_ptr)->operator_symbol;
        int precedence = 0;
        int right_associative = 0;
        ASTNode *right;
        ASTNode *combined;
        int next_min_precedence;

        if (!plugin_manager_get_operator(plugins, operator_symbol,
                                         &precedence, &right_associative) ||
            precedence < min_precedence) {
            break;
        }

        ++(*token_ptr);
        next_min_precedence = right_associative
                                  ? precedence
                                  : precedence + 1;
        right = parse_expression_bp(token_ptr, plugins, next_min_precedence);
        if (right == NULL) {
            free_tree(left);
            return NULL;
        }

        combined = create_operation_node(operator_symbol, left, right);
        if (combined == NULL) {
            return NULL;
        }
        left = combined;
    }

    return left;
}

ASTNode *parse_expression(Token *tokens, const PluginManager *plugins)
{
    Token *cursor;
    ASTNode *root;

    if (tokens == NULL || plugins == NULL) {
        return NULL;
    }

    cursor = tokens;
    root = parse_expression_bp(&cursor, plugins, 1);
    if (root != NULL && cursor->type != TOKEN_EOF) {
        free_tree(root);
        return NULL;
    }
    return root;
}

void free_tree(ASTNode *node)
{
    if (node == NULL) {
        return;
    }
    free_tree(node->left);
    free_tree(node->right);
    free(node);
}
