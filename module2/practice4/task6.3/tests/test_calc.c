#define _GNU_SOURCE
#include "unity.h"
#include "calculator.h"
#include "plugin_manager.h"
#include "parser.h"
#include "tokenizer.h"

#include <dlfcn.h>
#include <stdio.h>

static PluginManager plugins;

void setUp(void) {}
void tearDown(void) {}

static PluginStatus calculate_expression(const char *expression, double *result)
{
    Token tokens[256];
    int count = tokenize(expression, tokens, 256);
    ASTNode *tree;
    PluginStatus status = PLUGIN_STATUS_OK;

    if (count < 0) {
        return PLUGIN_STATUS_OPERATION_ERROR;
    }
    tree = parse_expression(tokens, &plugins);
    if (tree == NULL) {
        return PLUGIN_STATUS_OPERATION_ERROR;
    }
    *result = evaluate(tree, &plugins, &status);
    free_tree(tree);
    return status;
}

static int is_library_loaded(const char *path)
{
    void *handle = dlopen(path, RTLD_NOW | RTLD_NOLOAD);
    if (handle == NULL) {
        return 0;
    }
    (void)dlclose(handle);
    return 1;
}

void test_all_plugin_manifests_are_discovered(void)
{
    TEST_ASSERT_TRUE(plugins.count >= 5);
    TEST_ASSERT_TRUE(plugin_manager_get_operator(&plugins, '^', NULL, NULL));
}

void test_scanning_does_not_load_shared_objects(void)
{
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/add.so"));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/subtract.so"));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/multiply.so"));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/divide.so"));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/power.so"));
}

void test_addition_plugin(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("2 + 3", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 5.0, result);
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/add.so"));
}

void test_subtraction_plugin(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("9 - 4", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 5.0, result);
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/subtract.so"));
}

void test_multiplication_plugin(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("3 * 4", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 12.0, result);
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/multiply.so"));
}

void test_division_plugin(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("10 / 4", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 2.5, result);
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/divide.so"));
}

void test_power_plugin(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("2 ^ 3", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 8.0, result);
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/power.so"));
}

void test_precedence_is_read_from_manifests(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("2 + 3 * 4 ^ 2", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 50.0, result);
}

void test_right_associative_operator(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("2 ^ 3 ^ 2", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 512.0, result);
}

void test_parentheses_override_precedence(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("(2 + 3) * 4", &result));
    TEST_ASSERT_FLOAT_WITHIN(0.000001, 20.0, result);
}

void test_all_libraries_are_closed_after_expression(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OK,
                          calculate_expression("2 + 3 * 4 ^ 2 - 1", &result));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/add.so"));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/subtract.so"));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/multiply.so"));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/power.so"));
}

void test_division_by_zero_closes_library(void)
{
    double result = 0.0;
    TEST_ASSERT_EQUAL_INT(PLUGIN_STATUS_OPERATION_ERROR,
                          calculate_expression("5 / 0", &result));
    TEST_ASSERT_FALSE(is_library_loaded("./plugins/divide.so"));
}

void test_empty_plugin_directory_is_allowed(void)
{
    PluginManager empty = {0};
    TEST_ASSERT_EQUAL_INT(1,
                          plugin_manager_init(&empty, "./tests/empty_plugins"));
    TEST_ASSERT_EQUAL_UINT(0, empty.count);
    plugin_manager_destroy(&empty);
}

void test_unregistered_operator_is_rejected_by_parser(void)
{
    static const char candidates[] = "%@#$&~?";
    char expression[16];
    Token tokens[16];
    size_t i;

    for (i = 0; i < sizeof(candidates) - 1; ++i) {
        if (!plugin_manager_get_operator(&plugins, candidates[i], NULL, NULL)) {
            (void)snprintf(expression, sizeof(expression), "5 %c 2", candidates[i]);
            TEST_ASSERT_TRUE(tokenize(expression, tokens, 16) >= 0);
            TEST_ASSERT_NULL(parse_expression(tokens, &plugins));
            return;
        }
    }

    /* All candidate symbols are registered: no unknown punctuation remains. */
    TEST_ASSERT_TRUE(1);
}

void test_tokenizer_rejects_invalid_input_and_capacity(void)
{
    Token tokens[10];
    TEST_ASSERT_EQUAL_INT(-1, tokenize("2 &bad", tokens, 10));
    TEST_ASSERT_EQUAL_INT(-1, tokenize("1 + 2", tokens, 2));
}

void test_parser_rejects_incomplete_expression(void)
{
    Token tokens[32];
    TEST_ASSERT_TRUE(tokenize("2 +", tokens, 32) >= 0);
    TEST_ASSERT_NULL(parse_expression(tokens, &plugins));
}

int main(void)
{
    UNITY_BEGIN();
    if (!plugin_manager_init(&plugins, "./plugins")) {
        UNITY_END();
        return 1;
    }

    RUN_TEST(test_all_plugin_manifests_are_discovered);
    RUN_TEST(test_scanning_does_not_load_shared_objects);
    RUN_TEST(test_addition_plugin);
    RUN_TEST(test_subtraction_plugin);
    RUN_TEST(test_multiplication_plugin);
    RUN_TEST(test_division_plugin);
    RUN_TEST(test_power_plugin);
    RUN_TEST(test_precedence_is_read_from_manifests);
    RUN_TEST(test_right_associative_operator);
    RUN_TEST(test_parentheses_override_precedence);
    RUN_TEST(test_all_libraries_are_closed_after_expression);
    RUN_TEST(test_division_by_zero_closes_library);
    RUN_TEST(test_empty_plugin_directory_is_allowed);
    RUN_TEST(test_unregistered_operator_is_rejected_by_parser);
    RUN_TEST(test_tokenizer_rejects_invalid_input_and_capacity);
    RUN_TEST(test_parser_rejects_incomplete_expression);

    plugin_manager_destroy(&plugins);
    return UNITY_END();
}
