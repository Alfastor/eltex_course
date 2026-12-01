#include "contact_tree.h"

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_LEN 512

static int read_line(const char *prompt, char *buffer, size_t size)
{
    int ch;
    size_t length;

    printf("%s", prompt);
    if (fgets(buffer, (int)size, stdin) == NULL) {
        return 0;
    }

    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[length - 1] = '\0';
    } else {
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }

    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\r') {
        buffer[length - 1] = '\0';
    }

    return 1;
}

static void read_required_text(const char *prompt, char *destination,
                               size_t destination_size)
{
    char input[INPUT_LEN];

    for (;;) {
        if (!read_line(prompt, input, sizeof(input))) {
            exit(EXIT_SUCCESS);
        }
        if (input[0] == '\0') {
            puts("Это поле обязательно. Повторите ввод.");
            continue;
        }
        if (strlen(input) >= destination_size) {
            printf("Слишком длинное значение. Максимум символов: %zu.\n",
                   destination_size - 1);
            continue;
        }
        memcpy(destination, input, strlen(input) + 1);
        return;
    }
}

static void read_optional_text(const char *prompt, char *destination,
                               size_t destination_size)
{
    char input[INPUT_LEN];

    for (;;) {
        if (!read_line(prompt, input, sizeof(input))) {
            exit(EXIT_SUCCESS);
        }
        if (strlen(input) >= destination_size) {
            printf("Слишком длинное значение. Максимум символов: %zu.\n",
                   destination_size - 1);
            continue;
        }
        memcpy(destination, input, strlen(input) + 1);
        return;
    }
}

static void edit_text(const char *label, char *destination,
                      size_t destination_size, int required)
{
    char prompt[INPUT_LEN];
    char input[INPUT_LEN];

    snprintf(prompt, sizeof(prompt), "%s [%s] (Enter — оставить%s): ",
             label, destination,
             required ? "" : ", '-' — очистить");

    if (!read_line(prompt, input, sizeof(input))) {
        exit(EXIT_SUCCESS);
    }

    if (input[0] == '\0') {
        return;
    }

    if (!required && strcmp(input, "-") == 0) {
        destination[0] = '\0';
        return;
    }

    if (strlen(input) >= destination_size) {
        printf("Новое значение слишком длинное. Оставлено прежнее значение.\n");
        return;
    }
    memcpy(destination, input, strlen(input) + 1);
}

static void read_item_group(const char *label, char *items,
                            size_t item_size, size_t *count, int editing)
{
    char input[INPUT_LEN];
    char prompt[INPUT_LEN];
    size_t new_count;
    size_t i;

    if (editing) {
        snprintf(prompt, sizeof(prompt),
                 "%s: Enter — оставить, 0 — очистить, 1-%d — заменить: ",
                 label, MAX_ITEMS);
    } else {
        snprintf(prompt, sizeof(prompt), "%s (0-%d): ", label, MAX_ITEMS);
    }

    for (;;) {
        if (!read_line(prompt, input, sizeof(input))) {
            exit(EXIT_SUCCESS);
        }

        if (editing && input[0] == '\0') {
            return;
        }

        if (parse_size_value(input, 0, MAX_ITEMS, &new_count)) {
            break;
        }
        puts("Введите целое число от 0 до 3.");
    }

    *count = new_count;
    memset(items, 0, item_size * MAX_ITEMS);

    for (i = 0; i < new_count; ++i) {
        char item_prompt[INPUT_LEN];
        char *current_item = items + i * item_size;

        snprintf(item_prompt, sizeof(item_prompt), "%s №%zu: ", label, i + 1);
        read_required_text(item_prompt, current_item, item_size);
    }
}

static void print_contact(const Contact *contact, size_t number)
{
    size_t i;

    printf("\nКонтакт №%zu\n", number);
    printf("  Фамилия: %s\n", contact->surname);
    printf("  Имя: %s\n", contact->first_name);
    printf("  Отчество: %s\n",
           contact->patronymic[0] ? contact->patronymic : "не указано");
    printf("  Место работы: %s\n",
           contact->workplace[0] ? contact->workplace : "не указано");
    printf("  Должность: %s\n",
           contact->position[0] ? contact->position : "не указано");

    printf("  Телефоны:");
    if (contact->phone_count == 0) {
        printf(" не указаны\n");
    } else {
        printf("\n");
        for (i = 0; i < contact->phone_count; ++i) {
            printf("    %zu) %s\n", i + 1, contact->phones[i]);
        }
    }

    printf("  Адреса электронной почты:");
    if (contact->email_count == 0) {
        printf(" не указаны\n");
    } else {
        printf("\n");
        for (i = 0; i < contact->email_count; ++i) {
            printf("    %zu) %s\n", i + 1, contact->emails[i]);
        }
    }

    printf("  Социальные сети:");
    if (contact->social_count == 0) {
        printf(" не указаны\n");
    } else {
        printf("\n");
        for (i = 0; i < contact->social_count; ++i) {
            printf("    %zu) %s\n", i + 1, contact->social_links[i]);
        }
    }

    printf("  Профили в мессенджерах:");
    if (contact->messenger_count == 0) {
        printf(" не указаны\n");
    } else {
        printf("\n");
        for (i = 0; i < contact->messenger_count; ++i) {
            printf("    %zu) %s\n", i + 1, contact->messenger_profiles[i]);
        }
    }
}

static void print_tree_in_order(const Contact *root, size_t *number)
{
    if (root == NULL) {
        return;
    }

    print_tree_in_order(root->left, number);
    print_contact(root, (*number)++);
    print_tree_in_order(root->right, number);
}

static void show_all(const ContactTree *tree)
{
    size_t number = 1;

    if (tree->size == 0) {
        puts("Телефонная книга пуста.");
        return;
    }

    printf("\nВсего контактов: %zu\n", tree->size);
    print_tree_in_order(tree->root, &number);
}

static void report_rebalance(const ContactTree *tree, size_t previous_count)
{
    if (tree->rebalance_count > previous_count) {
        puts("Выполнена периодическая балансировка дерева.");
    }
}

static void add_contact(ContactTree *tree)
{
    Contact *contact = calloc(1, sizeof(*contact));
    size_t previous_rebalance_count = tree->rebalance_count;

    if (contact == NULL) {
        puts("Не удалось выделить память для контакта.");
        return;
    }

    puts("\nДобавление контакта");
    read_required_text("Фамилия: ", contact->surname, sizeof(contact->surname));
    read_required_text("Имя: ", contact->first_name, sizeof(contact->first_name));
    read_optional_text("Отчество (необязательно): ",
                       contact->patronymic, sizeof(contact->patronymic));
    read_optional_text("Место работы (необязательно): ",
                       contact->workplace, sizeof(contact->workplace));
    read_optional_text("Должность (необязательно): ",
                       contact->position, sizeof(contact->position));

    read_item_group("Телефоны", &contact->phones[0][0],
                    sizeof(contact->phones[0]), &contact->phone_count, 0);
    read_item_group("Адреса электронной почты", &contact->emails[0][0],
                    sizeof(contact->emails[0]), &contact->email_count, 0);
    read_item_group("Ссылки на социальные сети", &contact->social_links[0][0],
                    sizeof(contact->social_links[0]), &contact->social_count, 0);
    read_item_group("Профили в мессенджерах", &contact->messenger_profiles[0][0],
                    sizeof(contact->messenger_profiles[0]),
                    &contact->messenger_count, 0);

    if (!contact_tree_insert(tree, contact)) {
        free(contact);
        puts("Не удалось добавить контакт.");
        return;
    }
    puts("Контакт добавлен в бинарное дерево поиска.");
    report_rebalance(tree, previous_rebalance_count);
}

static int choose_contact(const ContactTree *tree, Contact **selected)
{
    char input[INPUT_LEN];
    size_t number;
    Contact *contact;

    if (tree->size == 0) {
        puts("Телефонная книга пуста.");
        return 0;
    }

    show_all(tree);
    for (;;) {
        if (!read_line("Введите номер контакта (0 — отмена): ",
                       input, sizeof(input))) {
            return 0;
        }

        if (!parse_size_value(input, 0, tree->size, &number)) {
            puts("Введите номер из показанного списка контактов.");
            continue;
        }
        if (number == 0) {
            return 0;
        }

        contact = contact_tree_get_by_number(tree, number);
        if (contact == NULL) {
            puts("Контакт не найден.");
            return 0;
        }
        *selected = contact;
        printf("Выбран контакт для операции: %s %s.\n",
               contact->surname, contact->first_name);
        return 1;
    }
}

static void edit_contact(ContactTree *tree)
{
    Contact *contact = NULL;
    size_t previous_rebalance_count = tree->rebalance_count;

    if (!choose_contact(tree, &contact)) {
        return;
    }

    puts("\nРедактирование контакта.");
    puts("Enter — оставить прежнее значение; '-' в необязательном поле — очистить его.");

    if (!contact_tree_remove(tree, contact)) {
        puts("Не удалось выбрать контакт для редактирования.");
        return;
    }

    edit_text("Фамилия", contact->surname, sizeof(contact->surname), 1);
    edit_text("Имя", contact->first_name, sizeof(contact->first_name), 1);
    edit_text("Отчество", contact->patronymic, sizeof(contact->patronymic), 0);
    edit_text("Место работы", contact->workplace, sizeof(contact->workplace), 0);
    edit_text("Должность", contact->position, sizeof(contact->position), 0);

    read_item_group("Телефоны", &contact->phones[0][0],
                    sizeof(contact->phones[0]), &contact->phone_count, 1);
    read_item_group("Адреса электронной почты", &contact->emails[0][0],
                    sizeof(contact->emails[0]), &contact->email_count, 1);
    read_item_group("Ссылки на социальные сети", &contact->social_links[0][0],
                    sizeof(contact->social_links[0]), &contact->social_count, 1);
    read_item_group("Профили в мессенджерах", &contact->messenger_profiles[0][0],
                    sizeof(contact->messenger_profiles[0]),
                    &contact->messenger_count, 1);

    if (!contact_tree_insert(tree, contact)) {
        free(contact);
        puts("Не удалось вернуть контакт в дерево.");
        return;
    }
    puts("Контакт обновлён и при необходимости перемещён в дереве.");
    report_rebalance(tree, previous_rebalance_count);
}

static void delete_contact(ContactTree *tree)
{
    Contact *contact = NULL;
    size_t previous_rebalance_count = tree->rebalance_count;

    if (!choose_contact(tree, &contact)) {
        return;
    }

    if (contact_tree_remove(tree, contact)) {
        free(contact);
        puts("Контакт удалён.");
        report_rebalance(tree, previous_rebalance_count);
    }
}

static void print_menu(void)
{
    puts("\n========== ТЕЛЕФОННАЯ КНИГА ==========");
    puts("1. Показать все контакты");
    puts("2. Добавить контакт");
    puts("3. Редактировать контакт");
    puts("4. Удалить контакт");
    puts("0. Выход");
    puts("Балансировка дерева выполняется после каждых 16 изменений.");
}

int main(void)
{
    ContactTree tree;
    char input[INPUT_LEN];
    size_t choice;

    setlocale(LC_ALL, "");
    contact_tree_init(&tree);

    for (;;) {
        print_menu();
        if (!read_line("Выберите действие: ", input, sizeof(input))) {
            break;
        }

        if (!parse_size_value(input, 0, 4, &choice)) {
            puts("Некорректный пункт меню. Введите число от 0 до 4.");
            continue;
        }

        switch (choice) {
            case 1:
                show_all(&tree);
                break;
            case 2:
                add_contact(&tree);
                break;
            case 3:
                edit_contact(&tree);
                break;
            case 4:
                delete_contact(&tree);
                break;
            case 0:
                contact_tree_destroy(&tree);
                puts("Работа программы завершена.");
                return EXIT_SUCCESS;
            default:
                break;
        }
    }

    contact_tree_destroy(&tree);
    puts("Работа программы завершена.");
    return EXIT_SUCCESS;
}
