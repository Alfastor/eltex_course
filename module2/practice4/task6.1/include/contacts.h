#ifndef CONTACTS_H
#define CONTACTS_H

#include <stddef.h>

#define CONTACT_NAME_LEN 64
#define CONTACT_TEXT_LEN 160
#define CONTACT_PHONE_LEN 32
#define CONTACT_EMAIL_LEN 100
#define CONTACT_MAX_ITEMS 3

typedef struct Contact {
    char surname[CONTACT_NAME_LEN];
    char first_name[CONTACT_NAME_LEN];
    char patronymic[CONTACT_NAME_LEN];
    char workplace[CONTACT_TEXT_LEN];
    char position[CONTACT_TEXT_LEN];

    char phones[CONTACT_MAX_ITEMS][CONTACT_PHONE_LEN];
    size_t phone_count;

    char emails[CONTACT_MAX_ITEMS][CONTACT_EMAIL_LEN];
    size_t email_count;

    char social_links[CONTACT_MAX_ITEMS][CONTACT_TEXT_LEN];
    size_t social_count;

    char messenger_profiles[CONTACT_MAX_ITEMS][CONTACT_TEXT_LEN];
    size_t messenger_count;

    struct Contact *prev;
    struct Contact *next;
} Contact;

typedef struct {
    Contact *head;
    Contact *tail;
    size_t size;
} ContactList;

/* Инициализирует пустой список. */
void contact_list_init(ContactList *list);

/*
 * Вставляет контакт в алфавитном порядке:
 * фамилия, имя, отчество. Возвращает 1 при успехе и 0 при ошибке.
 * Память под Contact выделяет вызывающая программа.
 */
int contact_list_insert_sorted(ContactList *list, Contact *contact);

/* Отсоединяет контакт от списка, но не освобождает его память.
 * Возвращает 1, если контакт находился в списке, иначе 0.
 */
int contact_list_unlink(ContactList *list, Contact *contact);

/* Возвращает контакт по его номеру, начиная нумерацию с 1. */
Contact *contact_list_get_by_number(const ContactList *list, size_t number);

/* Освобождает все узлы списка и снова инициализирует его. */
void contact_list_destroy(ContactList *list);

#endif
