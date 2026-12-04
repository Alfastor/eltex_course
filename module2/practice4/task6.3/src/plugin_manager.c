#define _POSIX_C_SOURCE 200809L
#include "plugin_manager.h"

#include <ctype.h>
#include <dlfcn.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define MANIFEST_LINE_MAX 512
#define PLUGIN_NAME_MAX 128
#define PLUGIN_LIBRARY_MAX 128
#define PLUGIN_PRECEDENCE_MAX 1000

typedef struct {
    char operator_symbol;
    char name[PLUGIN_NAME_MAX];
    char library[PLUGIN_LIBRARY_MAX];
    int precedence;
    int right_associative;
    int has_operator;
    int has_name;
    int has_library;
    int has_precedence;
    int has_associativity;
} PluginManifest;

static int has_suffix(const char *text, const char *suffix)
{
    size_t text_length = strlen(text);
    size_t suffix_length = strlen(suffix);

    return text_length >= suffix_length &&
           strcmp(text + text_length - suffix_length, suffix) == 0;
}

static char *trim(char *text)
{
    char *end;

    while (isspace((unsigned char)*text)) {
        ++text;
    }

    end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) {
        --end;
    }
    *end = '\0';
    return text;
}

static int valid_library_name(const char *library)
{
    return library != NULL && library[0] != '\0' &&
           strstr(library, "/") == NULL &&
           strstr(library, "\\") == NULL &&
           strcmp(library, ".") != 0 &&
           strcmp(library, "..") != 0 &&
           has_suffix(library, ".so");
}

static int valid_operator(char operator_symbol)
{
    unsigned char value = (unsigned char)operator_symbol;

    return ispunct(value) && operator_symbol != '.' &&
           operator_symbol != '(' && operator_symbol != ')';
}

static int parse_manifest(const char *manifest_path, PluginManifest *manifest)
{
    FILE *file;
    char line[MANIFEST_LINE_MAX];
    int valid = 1;

    memset(manifest, 0, sizeof(*manifest));
    file = fopen(manifest_path, "r");
    if (file == NULL) {
        return 0;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        char *entry = trim(line);
        char *separator;
        char *key;
        char *value;
        char *end = NULL;
        long parsed_precedence;

        if (entry[0] == '\0' || entry[0] == '#') {
            continue;
        }

        separator = strchr(entry, '=');
        if (separator == NULL) {
            valid = 0;
            break;
        }
        *separator = '\0';
        key = trim(entry);
        value = trim(separator + 1);

        if (strcmp(key, "operator") == 0) {
            if (manifest->has_operator || strlen(value) != 1 ||
                !valid_operator(value[0])) {
                valid = 0;
                break;
            }
            manifest->operator_symbol = value[0];
            manifest->has_operator = 1;
        } else if (strcmp(key, "name") == 0) {
            if (manifest->has_name || value[0] == '\0' ||
                strlen(value) >= sizeof(manifest->name)) {
                valid = 0;
                break;
            }
            memcpy(manifest->name, value, strlen(value) + 1);
            manifest->has_name = 1;
        } else if (strcmp(key, "library") == 0) {
            if (manifest->has_library ||
                strlen(value) >= sizeof(manifest->library) ||
                !valid_library_name(value)) {
                valid = 0;
                break;
            }
            memcpy(manifest->library, value, strlen(value) + 1);
            manifest->has_library = 1;
        } else if (strcmp(key, "precedence") == 0) {
            errno = 0;
            parsed_precedence = strtol(value, &end, 10);
            if (manifest->has_precedence || errno != 0 || end == value ||
                *end != '\0' || parsed_precedence < 1 ||
                parsed_precedence > PLUGIN_PRECEDENCE_MAX) {
                valid = 0;
                break;
            }
            manifest->precedence = (int)parsed_precedence;
            manifest->has_precedence = 1;
        } else if (strcmp(key, "associativity") == 0) {
            if (manifest->has_associativity) {
                valid = 0;
                break;
            }
            if (strcmp(value, "left") == 0) {
                manifest->right_associative = 0;
            } else if (strcmp(value, "right") == 0) {
                manifest->right_associative = 1;
            } else {
                valid = 0;
                break;
            }
            manifest->has_associativity = 1;
        } else {
            valid = 0;
            break;
        }
    }

    if (ferror(file)) {
        valid = 0;
    }
    if (fclose(file) != 0) {
        valid = 0;
    }

    return valid && manifest->has_operator && manifest->has_name &&
           manifest->has_library && manifest->has_precedence &&
           manifest->has_associativity;
}

static const OperationPlugin *find_plugin(const PluginManager *manager,
                                          char operator_symbol)
{
    size_t i;

    for (i = 0; i < manager->count; ++i) {
        if (manager->items[i].operator_symbol == operator_symbol) {
            return &manager->items[i];
        }
    }
    return NULL;
}

static int add_plugin(PluginManager *manager, const char *directory,
                      const char *manifest_filename)
{
    PluginManifest manifest;
    OperationPlugin *new_items;
    char manifest_path[MANIFEST_LINE_MAX];
    char library_path[MANIFEST_LINE_MAX];
    struct stat library_status;
    size_t i;
    size_t new_capacity;
    size_t directory_length;
    size_t library_length;

    if (snprintf(manifest_path, sizeof(manifest_path), "%s/%s",
                 directory, manifest_filename) >= (int)sizeof(manifest_path) ||
        !parse_manifest(manifest_path, &manifest)) {
        fprintf(stderr, "Некорректное описание плагина: %s\n",
                manifest_filename);
        return 0;
    }

    for (i = 0; i < manager->count; ++i) {
        if (manager->items[i].operator_symbol == manifest.operator_symbol) {
            fprintf(stderr, "Оператор '%c' объявлен более одного раза.\n",
                    manifest.operator_symbol);
            return 0;
        }
    }

    if (snprintf(library_path, sizeof(library_path), "%s/%s",
                 directory, manifest.library) >= (int)sizeof(library_path) ||
        stat(library_path, &library_status) != 0 ||
        !S_ISREG(library_status.st_mode)) {
        fprintf(stderr, "Библиотека '%s' для плагина '%s' не найдена.\n",
                manifest.library, manifest_filename);
        return 0;
    }

    if (manager->count == manager->capacity) {
        new_capacity = manager->capacity == 0 ? 4 : manager->capacity * 2;
        new_items = realloc(manager->items,
                            new_capacity * sizeof(*new_items));
        if (new_items == NULL) {
            return 0;
        }
        manager->items = new_items;
        manager->capacity = new_capacity;
    }

    directory_length = strlen(directory);
    library_length = strlen(manifest.library);
    manager->items[manager->count].path =
        malloc(directory_length + library_length + 2);
    manager->items[manager->count].name =
        malloc(strlen(manifest.name) + 1);
    if (manager->items[manager->count].path == NULL ||
        manager->items[manager->count].name == NULL) {
        free(manager->items[manager->count].path);
        free(manager->items[manager->count].name);
        manager->items[manager->count].path = NULL;
        manager->items[manager->count].name = NULL;
        return 0;
    }

    (void)snprintf(manager->items[manager->count].path,
                   directory_length + library_length + 2,
                   "%s/%s", directory, manifest.library);
    memcpy(manager->items[manager->count].name, manifest.name,
           strlen(manifest.name) + 1);
    manager->items[manager->count].operator_symbol = manifest.operator_symbol;
    manager->items[manager->count].precedence = manifest.precedence;
    manager->items[manager->count].right_associative =
        manifest.right_associative;
    ++manager->count;
    return 1;
}

int plugin_manager_init(PluginManager *manager, const char *directory)
{
    DIR *dir;
    struct dirent *entry;

    if (manager == NULL || directory == NULL || directory[0] == '\0') {
        return 0;
    }

    manager->items = NULL;
    manager->count = 0;
    manager->capacity = 0;

    dir = opendir(directory);
    if (dir == NULL) {
        return 0;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (!has_suffix(entry->d_name, ".plugin")) {
            continue;
        }
        if (!add_plugin(manager, directory, entry->d_name)) {
            closedir(dir);
            plugin_manager_destroy(manager);
            return 0;
        }
    }

    if (closedir(dir) != 0) {
        plugin_manager_destroy(manager);
        return 0;
    }
    return 1;
}

void plugin_manager_destroy(PluginManager *manager)
{
    size_t i;

    if (manager == NULL) {
        return;
    }

    for (i = 0; i < manager->count; ++i) {
        free(manager->items[i].path);
        free(manager->items[i].name);
    }
    free(manager->items);
    manager->items = NULL;
    manager->count = 0;
    manager->capacity = 0;
}

int plugin_manager_get_operator(const PluginManager *manager,
                                char operator_symbol,
                                int *precedence,
                                int *right_associative)
{
    const OperationPlugin *plugin;

    if (manager == NULL) {
        return 0;
    }

    plugin = find_plugin(manager, operator_symbol);
    if (plugin == NULL) {
        return 0;
    }

    if (precedence != NULL) {
        *precedence = plugin->precedence;
    }
    if (right_associative != NULL) {
        *right_associative = plugin->right_associative;
    }
    return 1;
}

PluginStatus plugin_manager_execute(const PluginManager *manager,
                                    char operator_symbol,
                                    double a,
                                    double b,
                                    double *result)
{
    const OperationPlugin *plugin;
    void *handle;
    void *symbol;
    const char *loader_error;
    math_operation operation = NULL;
    int operation_result;
    int close_result;

    if (manager == NULL || result == NULL) {
        return PLUGIN_STATUS_OPERATION_ERROR;
    }

    plugin = find_plugin(manager, operator_symbol);
    if (plugin == NULL) {
        return PLUGIN_STATUS_UNAVAILABLE;
    }

    handle = dlopen(plugin->path, RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        return PLUGIN_STATUS_LOAD_ERROR;
    }

    (void)dlerror();
    symbol = dlsym(handle, "calculate");
    loader_error = dlerror();
    if (loader_error != NULL || symbol == NULL) {
        (void)dlclose(handle);
        return PLUGIN_STATUS_SYMBOL_ERROR;
    }

    if (sizeof(operation) != sizeof(symbol)) {
        (void)dlclose(handle);
        return PLUGIN_STATUS_SYMBOL_ERROR;
    }
    memcpy(&operation, &symbol, sizeof(operation));

    operation_result = operation(a, b, result);
    close_result = dlclose(handle);
    if (close_result != 0) {
        return PLUGIN_STATUS_LOAD_ERROR;
    }

    return operation_result == 0 ? PLUGIN_STATUS_OK
                                 : PLUGIN_STATUS_OPERATION_ERROR;
}

void plugin_manager_print_available(const PluginManager *manager)
{
    size_t i;

    puts("Доступные операции:");
    if (manager == NULL || manager->count == 0) {
        puts("  Нет доступных математических операций.");
        return;
    }

    for (i = 0; i < manager->count; ++i) {
        printf("  %c — %s (приоритет %d, %s ассоциативность)\n",
               manager->items[i].operator_symbol,
               manager->items[i].name,
               manager->items[i].precedence,
               manager->items[i].right_associative ? "правая" : "левая");
    }
}
