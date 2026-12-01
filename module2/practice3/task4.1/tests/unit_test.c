#include "unity.h"
#include "phonebook.h"

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TEST_CONTACTS 16

static ContactList test_list;
static Contact *allocated_contacts[MAX_TEST_CONTACTS];
static size_t allocated_count;

void setUp(void)
{
    contact_list_init(&test_list);
    allocated_count = 0;
    memset(allocated_contacts, 0, sizeof(allocated_contacts));
}

void tearDown(void)
{
    size_t i;

    for (i = 0; i < allocated_count; ++i) {
        free(allocated_contacts[i]);
    }

    allocated_count = 0;
    contact_list_init(&test_list);
}

static Contact *make_contact(const char *surname, const char *first_name,
                             const char *patronymic)
{
    Contact *contact;

    if (allocated_count >= MAX_TEST_CONTACTS) {
        return NULL;
    }

    contact = calloc(1, sizeof(*contact));
    if (contact == NULL) {
        return NULL;
    }

    snprintf(contact->surname, sizeof(contact->surname), "%s", surname);
    snprintf(contact->first_name, sizeof(contact->first_name), "%s", first_name);
    snprintf(contact->patronymic, sizeof(contact->patronymic), "%s", patronymic);
    allocated_contacts[allocated_count++] = contact;
    return contact;
}

void test_list_initialization(void)
{
    TEST_ASSERT_NULL(test_list.head);
    TEST_ASSERT_NULL(test_list.tail);
    TEST_ASSERT_EQUAL_UINT(0, test_list.size);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));
    TEST_ASSERT_FALSE(contact_list_is_valid(NULL));

    contact_list_init(NULL);
}

void test_contact_comparison_uses_surname_first_name_and_patronymic(void)
{
    Contact *surname_a = make_contact("Adams", "Zoe", "");
    Contact *surname_b = make_contact("Baker", "Alex", "");
    Contact *first_a = make_contact("Stone", "Alex", "Zulu");
    Contact *first_b = make_contact("Stone", "Beth", "Aaron");
    Contact *patronymic_a = make_contact("Stone", "Alex", "Aaron");
    Contact *patronymic_b = make_contact("Stone", "Alex", "Zulu");

    TEST_ASSERT_NOT_NULL(surname_a);
    TEST_ASSERT_NOT_NULL(surname_b);
    TEST_ASSERT_NOT_NULL(first_a);
    TEST_ASSERT_NOT_NULL(first_b);
    TEST_ASSERT_NOT_NULL(patronymic_a);
    TEST_ASSERT_NOT_NULL(patronymic_b);

    TEST_ASSERT_TRUE(contact_compare(surname_a, surname_b) < 0);
    TEST_ASSERT_TRUE(contact_compare(first_a, first_b) < 0);
    TEST_ASSERT_TRUE(contact_compare(patronymic_a, patronymic_b) < 0);
    TEST_ASSERT_EQUAL_INT(0, contact_compare(NULL, surname_a));
    TEST_ASSERT_EQUAL_INT(0, contact_compare(surname_a, NULL));
}

void test_sorted_insertion_and_bidirectional_links(void)
{
    Contact *miller = make_contact("Miller", "Zoe", "");
    Contact *baker = make_contact("Baker", "Ann", "");
    Contact *adams_zoe = make_contact("Adams", "Zoe", "");
    Contact *adams_z = make_contact("Adams", "Alex", "Zulu");
    Contact *adams_a = make_contact("Adams", "Alex", "Aaron");
    Contact *expected[] = {adams_a, adams_z, adams_zoe, baker, miller};
    Contact *current;
    size_t i;

    TEST_ASSERT_NOT_NULL(miller);
    TEST_ASSERT_NOT_NULL(baker);
    TEST_ASSERT_NOT_NULL(adams_zoe);
    TEST_ASSERT_NOT_NULL(adams_z);
    TEST_ASSERT_NOT_NULL(adams_a);

    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, miller));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, baker));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, adams_zoe));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, adams_z));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, adams_a));

    TEST_ASSERT_EQUAL_UINT(5, test_list.size);
    TEST_ASSERT_EQUAL_PTR(adams_a, test_list.head);
    TEST_ASSERT_EQUAL_PTR(miller, test_list.tail);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));

    current = test_list.head;
    for (i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        TEST_ASSERT_EQUAL_PTR(expected[i], current);
        TEST_ASSERT_EQUAL_PTR(i == 0 ? NULL : expected[i - 1], current->prev);
        TEST_ASSERT_EQUAL_PTR(i + 1 == sizeof(expected) / sizeof(expected[0])
                                  ? NULL : expected[i + 1],
                              current->next);
        current = current->next;
    }
    TEST_ASSERT_NULL(current);
}

void test_equal_sort_keys_preserve_insertion_order(void)
{
    Contact *first = make_contact("Stone", "Alex", "Lee");
    Contact *second = make_contact("Stone", "Alex", "Lee");
    Contact *third = make_contact("Stone", "Alex", "Lee");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NOT_NULL(third);

    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, first));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, second));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, third));

    TEST_ASSERT_EQUAL_PTR(first, test_list.head);
    TEST_ASSERT_EQUAL_PTR(second, first->next);
    TEST_ASSERT_EQUAL_PTR(third, second->next);
    TEST_ASSERT_EQUAL_PTR(third, test_list.tail);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));
}

void test_destroy_frees_contacts_and_resets_list(void)
{
    Contact *first = make_contact("Adams", "Alex", "");
    Contact *second = make_contact("Baker", "Beth", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, first));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, second));

    contact_list_destroy(&test_list);
    allocated_count = 0;

    TEST_ASSERT_NULL(test_list.head);
    TEST_ASSERT_NULL(test_list.tail);
    TEST_ASSERT_EQUAL_UINT(0, test_list.size);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));
    contact_list_destroy(NULL);
}

void test_get_contact_by_number(void)
{
    Contact *first = make_contact("Adams", "Alex", "");
    Contact *second = make_contact("Baker", "Beth", "");
    Contact *third = make_contact("Clark", "Chris", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NOT_NULL(third);

    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, second));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, first));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, third));

    TEST_ASSERT_EQUAL_PTR(first, contact_list_get_by_number(&test_list, 1));
    TEST_ASSERT_EQUAL_PTR(second, contact_list_get_by_number(&test_list, 2));
    TEST_ASSERT_EQUAL_PTR(third, contact_list_get_by_number(&test_list, 3));
    TEST_ASSERT_NULL(contact_list_get_by_number(&test_list, 0));
    TEST_ASSERT_NULL(contact_list_get_by_number(&test_list, 4));
    TEST_ASSERT_NULL(contact_list_get_by_number(NULL, 1));
}

void test_unlink_first_middle_and_last_contacts(void)
{
    Contact *first = make_contact("Adams", "Alex", "");
    Contact *middle = make_contact("Baker", "Beth", "");
    Contact *last = make_contact("Clark", "Chris", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(middle);
    TEST_ASSERT_NOT_NULL(last);

    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, last));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, first));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, middle));

    TEST_ASSERT_TRUE(contact_list_unlink(&test_list, first));
    TEST_ASSERT_EQUAL_PTR(middle, test_list.head);
    TEST_ASSERT_NULL(middle->prev);
    TEST_ASSERT_EQUAL_UINT(2, test_list.size);
    TEST_ASSERT_NULL(first->prev);
    TEST_ASSERT_NULL(first->next);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));

    TEST_ASSERT_TRUE(contact_list_unlink(&test_list, middle));
    TEST_ASSERT_EQUAL_PTR(last, test_list.head);
    TEST_ASSERT_EQUAL_PTR(last, test_list.tail);
    TEST_ASSERT_NULL(last->prev);
    TEST_ASSERT_NULL(last->next);
    TEST_ASSERT_EQUAL_UINT(1, test_list.size);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));

    TEST_ASSERT_TRUE(contact_list_unlink(&test_list, last));
    TEST_ASSERT_NULL(test_list.head);
    TEST_ASSERT_NULL(test_list.tail);
    TEST_ASSERT_EQUAL_UINT(0, test_list.size);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));
}

void test_unlink_rejects_foreign_contact_and_null_arguments(void)
{
    Contact *member = make_contact("Adams", "Alex", "");
    Contact *foreign = make_contact("Baker", "Beth", "");

    TEST_ASSERT_NOT_NULL(member);
    TEST_ASSERT_NOT_NULL(foreign);
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, member));

    TEST_ASSERT_FALSE(contact_list_unlink(&test_list, foreign));
    TEST_ASSERT_FALSE(contact_list_unlink(&test_list, NULL));
    TEST_ASSERT_FALSE(contact_list_unlink(NULL, member));
    TEST_ASSERT_EQUAL_UINT(1, test_list.size);
    TEST_ASSERT_EQUAL_PTR(member, test_list.head);
    TEST_ASSERT_EQUAL_PTR(member, test_list.tail);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));
}

void test_reinsert_contact_after_edit_keeps_list_sorted(void)
{
    Contact *first = make_contact("Adams", "Alex", "");
    Contact *second = make_contact("Baker", "Beth", "");
    Contact *third = make_contact("Clark", "Chris", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NOT_NULL(third);

    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, first));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, second));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, third));

    TEST_ASSERT_TRUE(contact_list_unlink(&test_list, first));
    snprintf(first->surname, sizeof(first->surname), "%s", "Zulu");
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, first));

    TEST_ASSERT_EQUAL_PTR(second, test_list.head);
    TEST_ASSERT_EQUAL_PTR(first, test_list.tail);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));
}

void test_insert_rejects_invalid_arguments_and_already_linked_contact(void)
{
    Contact *contact = make_contact("Adams", "Alex", "");
    Contact *other = make_contact("Baker", "Beth", "");

    TEST_ASSERT_NOT_NULL(contact);
    TEST_ASSERT_NOT_NULL(other);

    TEST_ASSERT_FALSE(contact_list_insert_sorted(NULL, contact));
    TEST_ASSERT_FALSE(contact_list_insert_sorted(&test_list, NULL));
    TEST_ASSERT_TRUE(contact_list_insert_sorted(&test_list, contact));
    TEST_ASSERT_FALSE(contact_list_insert_sorted(&test_list, contact));

    other->next = contact;
    TEST_ASSERT_FALSE(contact_list_insert_sorted(&test_list, other));
    other->next = NULL;

    TEST_ASSERT_EQUAL_UINT(1, test_list.size);
    TEST_ASSERT_TRUE(contact_list_is_valid(&test_list));
}

void test_parse_size_value_accepts_values_in_range(void)
{
    size_t value = 99;

    TEST_ASSERT_TRUE(parse_size_value("0", 0, 3, &value));
    TEST_ASSERT_EQUAL_UINT(0, value);
    TEST_ASSERT_TRUE(parse_size_value("3", 0, 3, &value));
    TEST_ASSERT_EQUAL_UINT(3, value);
    TEST_ASSERT_TRUE(parse_size_value("2", 1, 3, &value));
    TEST_ASSERT_EQUAL_UINT(2, value);
}

void test_parse_size_value_rejects_invalid_input(void)
{
    size_t value = 99;

    TEST_ASSERT_FALSE(parse_size_value("", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("-1", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("4", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("1x", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("abc", 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("999999999999999999999999999999", 0, 3,
                                       &value));
    TEST_ASSERT_FALSE(parse_size_value("1", 0, 3, NULL));
    TEST_ASSERT_FALSE(parse_size_value(NULL, 0, 3, &value));
    TEST_ASSERT_FALSE(parse_size_value("1", 4, 3, &value));
}

int main(void)
{
    setlocale(LC_COLLATE, "C");

    UNITY_BEGIN();
    RUN_TEST(test_list_initialization);
    RUN_TEST(test_contact_comparison_uses_surname_first_name_and_patronymic);
    RUN_TEST(test_sorted_insertion_and_bidirectional_links);
    RUN_TEST(test_equal_sort_keys_preserve_insertion_order);
    RUN_TEST(test_destroy_frees_contacts_and_resets_list);
    RUN_TEST(test_get_contact_by_number);
    RUN_TEST(test_unlink_first_middle_and_last_contacts);
    RUN_TEST(test_unlink_rejects_foreign_contact_and_null_arguments);
    RUN_TEST(test_reinsert_contact_after_edit_keeps_list_sorted);
    RUN_TEST(test_insert_rejects_invalid_arguments_and_already_linked_contact);
    RUN_TEST(test_parse_size_value_accepts_values_in_range);
    RUN_TEST(test_parse_size_value_rejects_invalid_input);
    return UNITY_END();
}
