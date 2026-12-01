#include "contact_tree.h"
#include "unity.h"

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ContactTree test_tree;

void setUp(void)
{
    contact_tree_init(&test_tree);
}

void tearDown(void)
{
    contact_tree_destroy(&test_tree);
}

static Contact *make_contact(const char *surname, const char *first_name,
                             const char *patronymic)
{
    Contact *contact = calloc(1, sizeof(*contact));

    if (contact == NULL) {
        return NULL;
    }
    snprintf(contact->surname, sizeof(contact->surname), "%s", surname);
    snprintf(contact->first_name, sizeof(contact->first_name), "%s", first_name);
    snprintf(contact->patronymic, sizeof(contact->patronymic), "%s", patronymic);
    return contact;
}

static void assert_in_order(const char *const expected[], size_t count)
{
    size_t i;

    for (i = 0; i < count; ++i) {
        Contact *contact = contact_tree_get_by_number(&test_tree, i + 1);
        TEST_ASSERT_NOT_NULL(contact);
        TEST_ASSERT_EQUAL_STRING(expected[i], contact->surname);
    }
    TEST_ASSERT_NULL(contact_tree_get_by_number(&test_tree, 0));
    TEST_ASSERT_NULL(contact_tree_get_by_number(&test_tree, count + 1));
}

void test_tree_initialization(void)
{
    TEST_ASSERT_NULL(test_tree.root);
    TEST_ASSERT_EQUAL_UINT(0, test_tree.size);
    TEST_ASSERT_EQUAL_UINT(0, test_tree.operations_since_balance);
    TEST_ASSERT_EQUAL_UINT(0, test_tree.rebalance_count);
    TEST_ASSERT_EQUAL_UINT64(0, test_tree.next_sequence);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
}

void test_contact_comparison_uses_full_name(void)
{
    Contact *surname_a = make_contact("Adams", "Alex", "Zulu");
    Contact *surname_b = make_contact("Baker", "Alex", "Aaron");
    Contact *first_name_b = make_contact("Adams", "Beth", "Aaron");
    Contact *patronymic_a = make_contact("Adams", "Alex", "Aaron");

    TEST_ASSERT_NOT_NULL(surname_a);
    TEST_ASSERT_NOT_NULL(surname_b);
    TEST_ASSERT_NOT_NULL(first_name_b);
    TEST_ASSERT_NOT_NULL(patronymic_a);

    TEST_ASSERT_TRUE(contact_compare(surname_a, surname_b) < 0);
    TEST_ASSERT_TRUE(contact_compare(surname_a, first_name_b) < 0);
    TEST_ASSERT_TRUE(contact_compare(patronymic_a, surname_a) < 0);
    TEST_ASSERT_EQUAL_INT(0, contact_compare(NULL, surname_a));
    TEST_ASSERT_EQUAL_INT(0, contact_compare(surname_a, NULL));

    free(surname_a);
    free(surname_b);
    free(first_name_b);
    free(patronymic_a);
}

void test_insert_and_get_contacts_in_sorted_order(void)
{
    Contact *miller = make_contact("Miller", "Zoe", "");
    Contact *baker = make_contact("Baker", "Ann", "");
    Contact *adams = make_contact("Adams", "Alex", "");
    const char *expected[] = {"Adams", "Baker", "Miller"};

    TEST_ASSERT_NOT_NULL(miller);
    TEST_ASSERT_NOT_NULL(baker);
    TEST_ASSERT_NOT_NULL(adams);

    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, miller));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, baker));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, adams));
    TEST_ASSERT_EQUAL_UINT(3, test_tree.size);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    assert_in_order(expected, 3);
}

void test_duplicate_names_keep_insertion_order(void)
{
    Contact *first = make_contact("Stone", "Alex", "Lee");
    Contact *second = make_contact("Stone", "Alex", "Lee");
    Contact *third = make_contact("Stone", "Alex", "Lee");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NOT_NULL(third);
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, first));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, second));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, third));

    TEST_ASSERT_EQUAL_PTR(first, contact_tree_get_by_number(&test_tree, 1));
    TEST_ASSERT_EQUAL_PTR(second, contact_tree_get_by_number(&test_tree, 2));
    TEST_ASSERT_EQUAL_PTR(third, contact_tree_get_by_number(&test_tree, 3));
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
}

void test_remove_leaf_node(void)
{
    Contact *root = make_contact("Baker", "Alex", "");
    Contact *leaf = make_contact("Adams", "Alex", "");

    TEST_ASSERT_NOT_NULL(root);
    TEST_ASSERT_NOT_NULL(leaf);
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, root));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, leaf));
    TEST_ASSERT_TRUE(contact_tree_remove(&test_tree, leaf));
    TEST_ASSERT_EQUAL_UINT(1, test_tree.size);
    TEST_ASSERT_EQUAL_PTR(root, test_tree.root);
    TEST_ASSERT_NULL(leaf->left);
    TEST_ASSERT_NULL(leaf->right);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    free(leaf);
}

void test_remove_node_with_one_child(void)
{
    Contact *root = make_contact("Baker", "Alex", "");
    Contact *middle = make_contact("Adams", "Alex", "");
    Contact *child = make_contact("Aaron", "Alex", "");

    TEST_ASSERT_NOT_NULL(root);
    TEST_ASSERT_NOT_NULL(middle);
    TEST_ASSERT_NOT_NULL(child);
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, root));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, middle));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, child));
    TEST_ASSERT_TRUE(contact_tree_remove(&test_tree, middle));
    TEST_ASSERT_EQUAL_UINT(2, test_tree.size);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    TEST_ASSERT_EQUAL_PTR(child, test_tree.root->left);
    free(middle);
}

void test_remove_root_with_two_children(void)
{
    Contact *root = make_contact("Baker", "Alex", "");
    Contact *left = make_contact("Adams", "Alex", "");
    Contact *right = make_contact("Clark", "Alex", "");
    const char *expected[] = {"Adams", "Clark"};

    TEST_ASSERT_NOT_NULL(root);
    TEST_ASSERT_NOT_NULL(left);
    TEST_ASSERT_NOT_NULL(right);
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, root));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, left));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, right));
    TEST_ASSERT_TRUE(contact_tree_remove(&test_tree, root));
    TEST_ASSERT_EQUAL_UINT(2, test_tree.size);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    assert_in_order(expected, 2);
    free(root);
}

void test_remove_rejects_foreign_and_null_arguments(void)
{
    Contact *member = make_contact("Adams", "Alex", "");
    Contact *foreign = make_contact("Baker", "Beth", "");

    TEST_ASSERT_NOT_NULL(member);
    TEST_ASSERT_NOT_NULL(foreign);
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, member));
    TEST_ASSERT_FALSE(contact_tree_remove(&test_tree, foreign));
    TEST_ASSERT_FALSE(contact_tree_remove(&test_tree, NULL));
    TEST_ASSERT_FALSE(contact_tree_remove(NULL, member));
    TEST_ASSERT_EQUAL_UINT(1, test_tree.size);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    free(foreign);
}

void test_insert_rejects_null_and_duplicate_pointer(void)
{
    Contact *contact = make_contact("Adams", "Alex", "");

    TEST_ASSERT_NOT_NULL(contact);
    TEST_ASSERT_FALSE(contact_tree_insert(NULL, contact));
    TEST_ASSERT_FALSE(contact_tree_insert(&test_tree, NULL));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, contact));
    TEST_ASSERT_FALSE(contact_tree_insert(&test_tree, contact));
    TEST_ASSERT_EQUAL_UINT(1, test_tree.size);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
}

void test_edit_contact_and_reinsert_preserves_tree_order(void)
{
    Contact *adams = make_contact("Adams", "Alex", "");
    Contact *baker = make_contact("Baker", "Beth", "");
    Contact *clark = make_contact("Clark", "Chris", "");
    const char *before[] = {"Adams", "Baker", "Clark"};
    const char *after[] = {"Baker", "Clark", "Zulu"};
    uint64_t original_sequence;

    TEST_ASSERT_NOT_NULL(adams);
    TEST_ASSERT_NOT_NULL(baker);
    TEST_ASSERT_NOT_NULL(clark);
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, adams));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, baker));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, clark));
    assert_in_order(before, 3);

    original_sequence = adams->sequence;
    TEST_ASSERT_TRUE(contact_tree_remove(&test_tree, adams));
    snprintf(adams->surname, sizeof(adams->surname), "%s", "Zulu");
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, adams));
    TEST_ASSERT_EQUAL_UINT64(original_sequence, adams->sequence);
    assert_in_order(after, 3);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
}

void test_manual_rebalance_preserves_nodes_and_order(void)
{
    Contact *contacts[10];
    Contact *before[10];
    size_t i;

    for (i = 0; i < 10; ++i) {
        char surname[NAME_LEN];
        snprintf(surname, sizeof(surname), "Person%02zu", 9 - i);
        contacts[i] = make_contact(surname, "Name", "");
        TEST_ASSERT_NOT_NULL(contacts[i]);
        TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, contacts[i]));
    }
    for (i = 0; i < 10; ++i) {
        before[i] = contact_tree_get_by_number(&test_tree, i + 1);
    }

    TEST_ASSERT_TRUE(contact_tree_rebalance(&test_tree));
    TEST_ASSERT_EQUAL_UINT(1, test_tree.rebalance_count);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    for (i = 0; i < 10; ++i) {
        TEST_ASSERT_EQUAL_PTR(before[i],
                              contact_tree_get_by_number(&test_tree, i + 1));
    }
    TEST_ASSERT_TRUE(contact_tree_height(&test_tree) <= 4);
}

void test_periodic_rebalance_occurs_after_sixteen_insertions(void)
{
    Contact *contacts[CONTACT_TREE_REBALANCE_INTERVAL];
    size_t i;

    for (i = 0; i < CONTACT_TREE_REBALANCE_INTERVAL; ++i) {
        char surname[NAME_LEN];
        snprintf(surname, sizeof(surname), "Surname%03zu", i);
        contacts[i] = make_contact(surname, "Name", "");
        TEST_ASSERT_NOT_NULL(contacts[i]);
        TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, contacts[i]));
    }

    TEST_ASSERT_EQUAL_UINT(1, test_tree.rebalance_count);
    TEST_ASSERT_EQUAL_UINT(0, test_tree.operations_since_balance);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    TEST_ASSERT_TRUE(contact_tree_height(&test_tree) <= 5);
}

void test_periodic_rebalance_also_counts_deletions(void)
{
    Contact *contacts[CONTACT_TREE_REBALANCE_INTERVAL * 2];
    size_t i;

    for (i = 0; i < CONTACT_TREE_REBALANCE_INTERVAL * 2; ++i) {
        char surname[NAME_LEN];
        snprintf(surname, sizeof(surname), "Name%03zu", i);
        contacts[i] = make_contact(surname, "First", "");
        TEST_ASSERT_NOT_NULL(contacts[i]);
        TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, contacts[i]));
    }
    TEST_ASSERT_EQUAL_UINT(2, test_tree.rebalance_count);

    for (i = 0; i < CONTACT_TREE_REBALANCE_INTERVAL; ++i) {
        TEST_ASSERT_TRUE(contact_tree_remove(&test_tree, contacts[i]));
        free(contacts[i]);
    }

    TEST_ASSERT_EQUAL_UINT(3, test_tree.rebalance_count);
    TEST_ASSERT_EQUAL_UINT(CONTACT_TREE_REBALANCE_INTERVAL, test_tree.size);
    TEST_ASSERT_TRUE(contact_tree_height(&test_tree) <= 5);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
}

void test_balance_empty_tree_and_null_argument(void)
{
    TEST_ASSERT_TRUE(contact_tree_rebalance(&test_tree));
    TEST_ASSERT_EQUAL_UINT(1, test_tree.rebalance_count);
    TEST_ASSERT_FALSE(contact_tree_rebalance(NULL));
    TEST_ASSERT_EQUAL_UINT(0, contact_tree_height(&test_tree));
}

void test_destroy_resets_tree(void)
{
    Contact *first = make_contact("Adams", "Alex", "");
    Contact *second = make_contact("Baker", "Beth", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, first));
    TEST_ASSERT_TRUE(contact_tree_insert(&test_tree, second));
    contact_tree_destroy(&test_tree);

    TEST_ASSERT_NULL(test_tree.root);
    TEST_ASSERT_EQUAL_UINT(0, test_tree.size);
    TEST_ASSERT_EQUAL_UINT(0, test_tree.operations_since_balance);
    TEST_ASSERT_TRUE(contact_tree_is_valid(&test_tree));
    contact_tree_destroy(NULL);
}

void test_parse_size_value_accepts_valid_values(void)
{
    size_t value = 99;

    TEST_ASSERT_TRUE(parse_size_value("0", 0, 3, &value));
    TEST_ASSERT_EQUAL_UINT(0, value);
    TEST_ASSERT_TRUE(parse_size_value("3", 0, 3, &value));
    TEST_ASSERT_EQUAL_UINT(3, value);
    TEST_ASSERT_TRUE(parse_size_value("2", 1, 3, &value));
    TEST_ASSERT_EQUAL_UINT(2, value);
}

void test_parse_size_value_rejects_invalid_values(void)
{
    size_t value = 99;

    TEST_ASSERT_FALSE(parse_size_value("", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("-1", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("4", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("1x", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("abc", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("999999999999999999999999999999",
                                       0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("1", 0, 3, NULL));
    TEST_ASSERT_FALSE(parse_size_value(NULL, 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("1", 4, 3, &value));
}

int main(void)
{
    setlocale(LC_COLLATE, "C");
    UNITY_BEGIN();
    RUN_TEST(test_tree_initialization);
    RUN_TEST(test_contact_comparison_uses_full_name);
    RUN_TEST(test_insert_and_get_contacts_in_sorted_order);
    RUN_TEST(test_duplicate_names_keep_insertion_order);
    RUN_TEST(test_remove_leaf_node);
    RUN_TEST(test_remove_node_with_one_child);
    RUN_TEST(test_remove_root_with_two_children);
    RUN_TEST(test_remove_rejects_foreign_and_null_arguments);
    RUN_TEST(test_insert_rejects_null_and_duplicate_pointer);
    RUN_TEST(test_edit_contact_and_reinsert_preserves_tree_order);
    RUN_TEST(test_manual_rebalance_preserves_nodes_and_order);
    RUN_TEST(test_periodic_rebalance_occurs_after_sixteen_insertions);
    RUN_TEST(test_periodic_rebalance_also_counts_deletions);
    RUN_TEST(test_balance_empty_tree_and_null_argument);
    RUN_TEST(test_destroy_resets_tree);
    RUN_TEST(test_parse_size_value_accepts_valid_values);
    RUN_TEST(test_parse_size_value_rejects_invalid_values);
    return UNITY_END();
}
