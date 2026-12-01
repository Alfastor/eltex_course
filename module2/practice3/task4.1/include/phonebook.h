#ifndef PHONEBOOK_H
#define PHONEBOOK_H

#include <stddef.h>

#define NAME_LEN 64
#define TEXT_LEN 160
#define PHONE_LEN 32
#define EMAIL_LEN 100
#define MAX_ITEMS 3

typedef struct Contact {
    char surname[NAME_LEN];
    char first_name[NAME_LEN];
    char patronymic[NAME_LEN];
    char workplace[TEXT_LEN];
    char position[TEXT_LEN];

    char phones[MAX_ITEMS][PHONE_LEN];
    size_t phone_count;

    char emails[MAX_ITEMS][EMAIL_LEN];
    size_t email_count;

    char social_links[MAX_ITEMS][TEXT_LEN];
    size_t social_count;

    char messenger_profiles[MAX_ITEMS][TEXT_LEN];
    size_t messenger_count;

    struct Contact *prev;
    struct Contact *next;
} Contact;

typedef struct {
    Contact *head;
    Contact *tail;
    size_t size;
} ContactList;

void contact_list_init(ContactList *list);
int contact_compare(const Contact *left, const Contact *right);
int contact_list_insert_sorted(ContactList *list, Contact *contact);
int contact_list_unlink(ContactList *list, Contact *contact);
Contact *contact_list_get_by_number(const ContactList *list, size_t number);
void contact_list_destroy(ContactList *list);
int contact_list_is_valid(const ContactList *list);
int parse_size_value(const char *text, size_t min_value, size_t max_value,
                     size_t *result);

#endif
