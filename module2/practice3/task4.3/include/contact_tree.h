#ifndef CONTACT_TREE_H
#define CONTACT_TREE_H

#include <stddef.h>
#include <stdint.h>

#define NAME_LEN 64
#define TEXT_LEN 160
#define PHONE_LEN 32
#define EMAIL_LEN 100
#define MAX_ITEMS 3
#define CONTACT_TREE_REBALANCE_INTERVAL 16U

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

    uint64_t sequence;
    struct Contact *left;
    struct Contact *right;
} Contact;

typedef struct {
    Contact *root;
    size_t size;
    size_t operations_since_balance;
    size_t rebalance_count;
    uint64_t next_sequence;
} ContactTree;

void contact_tree_init(ContactTree *tree);
int contact_compare(const Contact *left, const Contact *right);
int contact_tree_insert(ContactTree *tree, Contact *contact);
int contact_tree_remove(ContactTree *tree, Contact *contact);
Contact *contact_tree_get_by_number(const ContactTree *tree, size_t number);
void contact_tree_destroy(ContactTree *tree);
int contact_tree_rebalance(ContactTree *tree);
int contact_tree_is_valid(const ContactTree *tree);
size_t contact_tree_height(const ContactTree *tree);
int parse_size_value(const char *text, size_t min_value, size_t max_value,
                     size_t *result);

#endif
