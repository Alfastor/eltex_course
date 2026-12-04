#include "calculator.h"

double evaluate(ASTNode *node, const PluginManager *plugins, PluginStatus *status)
{
    double left;
    double right;
    double result = 0.0;

    if (status == NULL || node == NULL || plugins == NULL) {
        if (status != NULL) {
            *status = PLUGIN_STATUS_OPERATION_ERROR;
        }
        return 0.0;
    }

    if (*status != PLUGIN_STATUS_OK) {
        return 0.0;
    }

    if (node->kind == AST_NUMBER) {
        return node->value;
    }

    left = evaluate(node->left, plugins, status);
    if (*status != PLUGIN_STATUS_OK) {
        return 0.0;
    }

    right = evaluate(node->right, plugins, status);
    if (*status != PLUGIN_STATUS_OK) {
        return 0.0;
    }

    *status = plugin_manager_execute(plugins, node->operator_symbol,
                                     left, right, &result);
    return *status == PLUGIN_STATUS_OK ? result : 0.0;
}
