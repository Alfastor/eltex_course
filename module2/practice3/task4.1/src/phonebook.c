#include "phonebook.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

void contact_list_init(ContactList *list)
{
    if (list == NULL) {
        return;
    }

    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

int contact_compare(const Contact *left, const Contact *right)
{
    int result;

    if (left == NULL || right == NULL) {
        return 0;
    }

    result = strcoll(left->surname, right->surname);
    if (result != 0) {
        return result;
    }

    result = strcoll(left->first_name, right->first_name);
    if (result != 0) {
        return result;
    }

    return strcoll(left->patronymic, right->patronymic);
}

int contact_list_insert_sorted(ContactList *list, Contact *contact)
{
    Contact *current;

    if (list == NULL || contact == NULL ||
        contact->prev != NULL || contact->next != NULL) {
        return 0;
    }

    for (current = list->head; current != NULL; current = current->next) {
        if (current == contact) {
            return 0;
        }
    }

    current = list->head;
    while (current != NULL && contact_compare(current, contact) <= 0) {
        current = current->next;
    }

    if (current == NULL) {
        contact->prev = list->tail;
        if (list->tail != NULL) {
            list->tail->next = contact;
        } else {
            list->head = contact;
        }
        list->tail = contact;
    } else {
        contact->next = current;
        contact->prev = current->prev;

        if (current->prev != NULL) {
            current->prev->next = contact;
        } else {
            list->head = contact;
        }

        current->prev = contact;
    }

    ++list->size;
    return 1;
}

int contact_list_unlink(ContactList *list, Contact *contact)
{
    Contact *current;

    if (list == NULL || contact == NULL) {
        return 0;
    }

    for (current = list->head; current != NULL; current = current->next) {
        if (current == contact) {
            if (contact->prev != NULL) {
                contact->prev->next = contact->next;
            } else {
                list->head = contact->next;
            }

            if (contact->next != NULL) {
                contact->next->prev = contact->prev;
            } else {
                list->tail = contact->prev;
            }

            contact->prev = NULL;
            contact->next = NULL;
            --list->size;
            return 1;
        }
    }

    return 0;
}

Contact *contact_list_get_by_number(const ContactList *list, size_t number)
{
    Contact *current;
    size_t i;

    if (list == NULL || number == 0 || number > list->size) {
        return NULL;
    }

    current = list->head;
    for (i = 1; i < number; ++i) {
        current = current->next;
    }

    return current;
}

void contact_list_destroy(ContactList *list)
{
    Contact *current;

    if (list == NULL) {
        return;
    }

    current = list->head;
    while (current != NULL) {
        Contact *next = current->next;
        free(current);
        current = next;
    }

    contact_list_init(list);
}

int contact_list_is_valid(const ContactList *list)
{
    const Contact *current;
    const Contact *previous = NULL;
    size_t count = 0;

    if (list == NULL) {
        return 0;
    }

    if ((list->head == NULL) != (list->tail == NULL)) {
        return 0;
    }

    if ((list->head == NULL) != (list->size == 0)) {
        return 0;
    }

    if (list->head != NULL && list->head->prev != NULL) {
        return 0;
    }

    if (list->tail != NULL && list->tail->next != NULL) {
        return 0;
    }

    for (current = list->head; current != NULL; current = current->next) {
        if (current->prev != previous) {
            return 0;
        }
        if (previous != NULL && contact_compare(previous, current) > 0) {
            return 0;
        }

        previous = current;
        ++count;
        if (count > list->size) {
            return 0;
        }
    }

    return count == list->size && previous == list->tail;
}

int parse_size_value(const char *text, size_t min_value, size_t max_value,
                     size_t *result)
{
    char *end = NULL;
    unsigned long value;

    if (text == NULL || result == NULL || text[0] == '\0' || text[0] == '-') {
        return 0;
    }

    errno = 0;
    value = strtoul(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        value < min_value || value > max_value) {
        return 0;
    }

    *result = (size_t)value;
    return 1;
}
