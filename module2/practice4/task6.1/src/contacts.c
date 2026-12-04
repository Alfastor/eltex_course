#include "contacts.h"

#include <stdlib.h>
#include <string.h>

static int compare_contact(const Contact *left, const Contact *right)
{
    int result = strcoll(left->surname, right->surname);
    if (result != 0) {
        return result;
    }

    result = strcoll(left->first_name, right->first_name);
    if (result != 0) {
        return result;
    }

    return strcoll(left->patronymic, right->patronymic);
}

void contact_list_init(ContactList *list)
{
    if (list == NULL) {
        return;
    }

    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

int contact_list_insert_sorted(ContactList *list, Contact *contact)
{
    Contact *current;

    if (list == NULL || contact == NULL) {
        return 0;
    }

    current = list->head;
    while (current != NULL && compare_contact(current, contact) <= 0) {
        current = current->next;
    }

    if (current == NULL) {
        contact->next = NULL;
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

    current = list->head;
    while (current != NULL && current != contact) {
        current = current->next;
    }

    if (current == NULL) {
        return 0;
    }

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

Contact *contact_list_get_by_number(const ContactList *list, size_t number)
{
    Contact *current;
    size_t index;

    if (list == NULL || number == 0 || number > list->size) {
        return NULL;
    }

    if (number - 1 <= list->size - number) {
        current = list->head;
        for (index = 1; index < number; ++index) {
            current = current->next;
        }
    } else {
        current = list->tail;
        for (index = list->size; index > number; --index) {
            current = current->prev;
        }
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
