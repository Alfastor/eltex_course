#include "calculator.h"
#include "input.h"
#include "parser.h"
#include "plugin_manager.h"
#include "tokenizer.h"

#include <stdio.h>
#include <string.h>

static void print_status(PluginStatus status)
{
    switch (status) {
        case PLUGIN_STATUS_UNAVAILABLE:
            puts("  [Ошибка] Для этой операции нет библиотеки в каталоге plugins.");
            break;
        case PLUGIN_STATUS_LOAD_ERROR:
            puts("  [Ошибка] Не удалось загрузить динамическую библиотеку.");
            break;
        case PLUGIN_STATUS_SYMBOL_ERROR:
            puts("  [Ошибка] В библиотеке отсутствует функция calculate().");
            break;
        case PLUGIN_STATUS_OPERATION_ERROR:
            puts("  [Ошибка] Операция не может быть выполнена (например, деление на ноль).");
            break;
        case PLUGIN_STATUS_OK:
        default:
            break;
    }
}

int main(int argc, char **argv)
{
    const char *plugin_directory = argc > 1 ? argv[1] : "./plugins";
    PluginManager plugins = {0};
    char expression[MAX_EXPR_LEN];
    Token tokens[MAX_EXPR_LEN];

    if (argc > 2) {
        fprintf(stderr, "Использование: %s [каталог_библиотек]\n", argv[0]);
        return 1;
    }

    if (!plugin_manager_init(&plugins, plugin_directory)) {
        fprintf(stderr, "Не удалось прочитать каталог библиотек: %s\n",
                plugin_directory);
        return 1;
    }

    puts("=== КАЛЬКУЛЯТОР С ДИНАМИЧЕСКИМИ БИБЛИОТЕКАМИ ===");
    puts("Примеры: 2 + 3 * (4 - 1)");
    puts("Для выхода введите 'exit' или пустую строку.");
    plugin_manager_print_available(&plugins);
    puts("Библиотеки пока не загружены; они открываются только при выполнении операции.\n");

    for (;;) {
        int token_count;
        ASTNode *tree;
        PluginStatus status = PLUGIN_STATUS_OK;
        double result;

        printf("Введите выражение: ");
        fflush(stdout);
        if (!input_read_line(expression, sizeof(expression))) {
            break;
        }

        if (input_is_empty(expression) || strcmp(expression, "exit") == 0) {
            break;
        }

        token_count = tokenize(expression, tokens, MAX_EXPR_LEN);
        if (token_count < 0) {
            puts("  [Ошибка] Недопустимый символ или слишком длинное выражение.");
            continue;
        }

        tree = parse_expression(tokens, &plugins);
        if (tree == NULL) {
            puts("  [Ошибка] Синтаксическая ошибка или оператор не зарегистрирован.");
            continue;
        }

        result = evaluate(tree, &plugins, &status);
        if (status == PLUGIN_STATUS_OK) {
            printf("  = %g\n", result);
        } else {
            print_status(status);
        }

        free_tree(tree);
    }

    plugin_manager_destroy(&plugins);
    puts("Выход из программы.");
    return 0;
}
