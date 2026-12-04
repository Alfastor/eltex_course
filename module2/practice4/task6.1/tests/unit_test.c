#include "contacts.h"
#include "unity.h"

#include <stdio.h>
#include <stdlib.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static Contact *make_contact(const char *surname,
                             const char *first_name,
                             const char *patronymic)
{
    Contact *contact = calloc(1, sizeof(*contact));

    if (contact == NULL) {
        return NULL;
    }

    (void)snprintf(contact->surname, sizeof(contact->surname), "%s", surname);
    (void)snprintf(contact->first_name, sizeof(contact->first_name), "%s",
                   first_name);
    (void)snprintf(contact->patronymic, sizeof(contact->patronymic), "%s",
                   patronymic);
    return contact;
}

static void assert_list_invariants(const ContactList *list)
{
    const Contact *current;
    const Contact *previous = NULL;
    size_t forward_count = 0;
    size_t backward_count = 0;

    TEST_ASSERT_NOT_NULL(list);

    if (list->size == 0) {
        TEST_ASSERT_NULL(list->head);
        TEST_ASSERT_NULL(list->tail);
        return;
    }

    TEST_ASSERT_NOT_NULL(list->head);
    TEST_ASSERT_NOT_NULL(list->tail);
    TEST_ASSERT_NULL(list->head->prev);
    TEST_ASSERT_NULL(list->tail->next);

    current = list->head;
    while (current != NULL) {
        TEST_ASSERT_EQUAL_PTR(previous, current->prev);
        previous = current;
        current = current->next;
        ++forward_count;
    }

    TEST_ASSERT_EQUAL_PTR(list->tail, previous);
    TEST_ASSERT_EQUAL_UINT(list->size, forward_count);

    current = list->tail;
    previous = NULL;
    while (current != NULL) {
        TEST_ASSERT_EQUAL_PTR(previous, current->next);
        previous = current;
        current = current->prev;
        ++backward_count;
    }

    TEST_ASSERT_EQUAL_PTR(list->head, previous);
    TEST_ASSERT_EQUAL_UINT(list->size, backward_count);
}

void test_init_creates_empty_list(void)
{
    ContactList list;

    contact_list_init(&list);

    TEST_ASSERT_NULL(list.head);
    TEST_ASSERT_NULL(list.tail);
    TEST_ASSERT_EQUAL_UINT(0, list.size);
    assert_list_invariants(&list);
}

void test_insert_into_empty_list(void)
{
    ContactList list;
    Contact *contact = make_contact("Smith", "John", "A");

    TEST_ASSERT_NOT_NULL(contact);
    contact_list_init(&list);

    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, contact));
    TEST_ASSERT_EQUAL_PTR(contact, list.head);
    TEST_ASSERT_EQUAL_PTR(contact, list.tail);
    TEST_ASSERT_NULL(contact->prev);
    TEST_ASSERT_NULL(contact->next);
    TEST_ASSERT_EQUAL_UINT(1, list.size);
    assert_list_invariants(&list);

    contact_list_destroy(&list);
    assert_list_invariants(&list);
}

void test_insert_keeps_contacts_sorted_and_links_consistent(void)
{
    ContactList list;
    Contact *miller = make_contact("Miller", "John", "A");
    Contact *clark = make_contact("Clark", "Alice", "A");
    Contact *wilson = make_contact("Wilson", "Peter", "A");
    Contact *adams = make_contact("Adams", "Bob", "A");
    Contact *brown = make_contact("Brown", "Carol", "A");

    TEST_ASSERT_NOT_NULL(miller);
    TEST_ASSERT_NOT_NULL(clark);
    TEST_ASSERT_NOT_NULL(wilson);
    TEST_ASSERT_NOT_NULL(adams);
    TEST_ASSERT_NOT_NULL(brown);

    contact_list_init(&list);
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, miller));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, clark));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, wilson));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, adams));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, brown));

    TEST_ASSERT_EQUAL_PTR(adams, list.head);
    TEST_ASSERT_EQUAL_PTR(brown, adams->next);
    TEST_ASSERT_EQUAL_PTR(clark, brown->next);
    TEST_ASSERT_EQUAL_PTR(miller, clark->next);
    TEST_ASSERT_EQUAL_PTR(wilson, miller->next);
    TEST_ASSERT_EQUAL_PTR(wilson, list.tail);
    assert_list_invariants(&list);

    contact_list_destroy(&list);
    assert_list_invariants(&list);
}

void test_insert_orders_equal_surnames_by_first_name_and_patronymic(void)
{
    ContactList list;
    Contact *mikhail = make_contact("Ivanov", "Mikhail", "Sergeevich");
    Contact *alexey_petrovich = make_contact("Ivanov", "Alexey", "Petrovich");
    Contact *alexey_andreevich = make_contact("Ivanov", "Alexey", "Andreevich");

    TEST_ASSERT_NOT_NULL(mikhail);
    TEST_ASSERT_NOT_NULL(alexey_petrovich);
    TEST_ASSERT_NOT_NULL(alexey_andreevich);

    contact_list_init(&list);
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, mikhail));
    TEST_ASSERT_EQUAL_INT(1,
                          contact_list_insert_sorted(&list, alexey_petrovich));
    TEST_ASSERT_EQUAL_INT(1,
                          contact_list_insert_sorted(&list, alexey_andreevich));

    TEST_ASSERT_EQUAL_PTR(alexey_andreevich, list.head);
    TEST_ASSERT_EQUAL_PTR(alexey_petrovich, list.head->next);
    TEST_ASSERT_EQUAL_PTR(mikhail, list.tail);
    assert_list_invariants(&list);

    contact_list_destroy(&list);
}

void test_get_by_number_returns_contacts_from_both_ends(void)
{
    ContactList list;
    Contact *first = make_contact("Adams", "A", "");
    Contact *second = make_contact("Brown", "B", "");
    Contact *third = make_contact("Clark", "C", "");
    Contact *fourth = make_contact("Davis", "D", "");
    Contact *fifth = make_contact("Evans", "E", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NOT_NULL(third);
    TEST_ASSERT_NOT_NULL(fourth);
    TEST_ASSERT_NOT_NULL(fifth);

    contact_list_init(&list);
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, third));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, first));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, fifth));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, second));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, fourth));

    TEST_ASSERT_EQUAL_PTR(first, contact_list_get_by_number(&list, 1));
    TEST_ASSERT_EQUAL_PTR(second, contact_list_get_by_number(&list, 2));
    TEST_ASSERT_EQUAL_PTR(third, contact_list_get_by_number(&list, 3));
    TEST_ASSERT_EQUAL_PTR(fourth, contact_list_get_by_number(&list, 4));
    TEST_ASSERT_EQUAL_PTR(fifth, contact_list_get_by_number(&list, 5));
    TEST_ASSERT_NULL(contact_list_get_by_number(&list, 0));
    TEST_ASSERT_NULL(contact_list_get_by_number(&list, 6));

    contact_list_destroy(&list);
}

void test_unlink_head_middle_and_tail(void)
{
    ContactList list;
    Contact *first = make_contact("Adams", "A", "");
    Contact *middle = make_contact("Brown", "B", "");
    Contact *last = make_contact("Clark", "C", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(middle);
    TEST_ASSERT_NOT_NULL(last);

    contact_list_init(&list);
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, middle));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, last));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, first));

    TEST_ASSERT_EQUAL_INT(1, contact_list_unlink(&list, middle));
    TEST_ASSERT_NULL(middle->prev);
    TEST_ASSERT_NULL(middle->next);
    TEST_ASSERT_EQUAL_PTR(first, list.head);
    TEST_ASSERT_EQUAL_PTR(last, list.tail);
    assert_list_invariants(&list);
    free(middle);

    TEST_ASSERT_EQUAL_INT(1, contact_list_unlink(&list, first));
    TEST_ASSERT_EQUAL_PTR(last, list.head);
    TEST_ASSERT_EQUAL_PTR(last, list.tail);
    assert_list_invariants(&list);
    free(first);

    TEST_ASSERT_EQUAL_INT(1, contact_list_unlink(&list, last));
    TEST_ASSERT_NULL(list.head);
    TEST_ASSERT_NULL(list.tail);
    TEST_ASSERT_EQUAL_UINT(0, list.size);
    assert_list_invariants(&list);
    free(last);
}

void test_unlink_rejects_contact_not_in_list(void)
{
    ContactList list;
    Contact *inside = make_contact("Adams", "A", "");
    Contact *outside = make_contact("Brown", "B", "");

    TEST_ASSERT_NOT_NULL(inside);
    TEST_ASSERT_NOT_NULL(outside);

    contact_list_init(&list);
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, inside));

    TEST_ASSERT_EQUAL_INT(0, contact_list_unlink(&list, outside));
    TEST_ASSERT_EQUAL_PTR(inside, list.head);
    TEST_ASSERT_EQUAL_PTR(inside, list.tail);
    TEST_ASSERT_EQUAL_UINT(1, list.size);
    assert_list_invariants(&list);

    free(outside);
    contact_list_destroy(&list);
}

void test_destroy_resets_list(void)
{
    ContactList list;
    Contact *first = make_contact("Adams", "A", "");
    Contact *second = make_contact("Brown", "B", "");

    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(second);

    contact_list_init(&list);
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, first));
    TEST_ASSERT_EQUAL_INT(1, contact_list_insert_sorted(&list, second));

    contact_list_destroy(&list);

    TEST_ASSERT_NULL(list.head);
    TEST_ASSERT_NULL(list.tail);
    TEST_ASSERT_EQUAL_UINT(0, list.size);
    assert_list_invariants(&list);

    contact_list_destroy(&list);
    assert_list_invariants(&list);
}

void test_null_arguments_are_handled(void)
{
    ContactList list;
    Contact *contact = make_contact("Adams", "A", "");

    TEST_ASSERT_NOT_NULL(contact);
    contact_list_init(NULL);
    contact_list_destroy(NULL);
    TEST_ASSERT_EQUAL_INT(0, contact_list_insert_sorted(NULL, contact));
    TEST_ASSERT_EQUAL_INT(0, contact_list_insert_sorted(&list, NULL));
    TEST_ASSERT_EQUAL_INT(0, contact_list_unlink(NULL, contact));
    TEST_ASSERT_EQUAL_INT(0, contact_list_unlink(&list, NULL));
    TEST_ASSERT_NULL(contact_list_get_by_number(NULL, 1));

    contact_list_init(&list);
    TEST_ASSERT_NULL(contact_list_get_by_number(&list, 1));
    free(contact);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_creates_empty_list);
    RUN_TEST(test_insert_into_empty_list);
    RUN_TEST(test_insert_keeps_contacts_sorted_and_links_consistent);
    RUN_TEST(test_insert_orders_equal_surnames_by_first_name_and_patronymic);
    RUN_TEST(test_get_by_number_returns_contacts_from_both_ends);
    RUN_TEST(test_unlink_head_middle_and_tail);
    RUN_TEST(test_unlink_rejects_contact_not_in_list);
    RUN_TEST(test_destroy_resets_list);
    RUN_TEST(test_null_arguments_are_handled);
    return UNITY_END();
}
