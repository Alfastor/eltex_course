#ifndef PLUGIN_MANAGER_H
#define PLUGIN_MANAGER_H

#include <stddef.h>

typedef int (*math_operation)(double a, double b, double *result);

typedef enum {
    PLUGIN_STATUS_OK = 0,
    PLUGIN_STATUS_UNAVAILABLE,
    PLUGIN_STATUS_LOAD_ERROR,
    PLUGIN_STATUS_SYMBOL_ERROR,
    PLUGIN_STATUS_OPERATION_ERROR
} PluginStatus;

typedef struct {
    char operator_symbol;
    char *path;
    char *name;
    int precedence;
    int right_associative;
} OperationPlugin;

typedef struct {
    OperationPlugin *items;
    size_t count;
    size_t capacity;
} PluginManager;

/* Reads *.plugin manifests; does not load any shared object. */
int plugin_manager_init(PluginManager *manager, const char *directory);
void plugin_manager_destroy(PluginManager *manager);
int plugin_manager_get_operator(const PluginManager *manager,
                                char operator_symbol,
                                int *precedence,
                                int *right_associative);
PluginStatus plugin_manager_execute(const PluginManager *manager,
                                    char operator_symbol,
                                    double a,
                                    double b,
                                    double *result);
void plugin_manager_print_available(const PluginManager *manager);

#endif
