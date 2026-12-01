#include "message_generator.h"
#include "priority_queue.h"

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_INITIAL_MESSAGES 100000

static bool read_line(const char *prompt, char *buffer, size_t capacity)
{
    size_t length;
    int ch;

    printf("%s", prompt);
    if (fgets(buffer, (int)capacity, stdin) == NULL) {
        return false;
    }

    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[length - 1] = '\0';
        return true;
    }

    if (!feof(stdin)) {
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
        return false;
    }

    return true;
}

static bool read_integer(const char *prompt, int minimum, int maximum,
                         int *result)
{
    char input[64];
    char *end;
    long value;

    if (!read_line(prompt, input, sizeof(input))) {
        if (feof(stdin)) {
            *result = 0;
            return true;
        }
        puts("Некорректный ввод.");
        return false;
    }

    errno = 0;
    value = strtol(input, &end, 10);
    while (*end == ' ' || *end == '\t' || *end == '\r') {
        end++;
    }

    if (errno != 0 || end == input || *end != '\0' ||
        value < minimum || value > maximum) {
        printf("Введите целое число от %d до %d.\n", minimum, maximum);
        return false;
    }

    *result = (int)value;
    return true;
}

static bool parse_message_count(const char *argument, size_t *count)
{
    char *end;
    unsigned long long value;

    errno = 0;
    value = strtoull(argument, &end, 10);
    if (errno != 0 || end == argument || *end != '\0' ||
        value > MAX_INITIAL_MESSAGES) {
        return false;
    }

    *count = (size_t)value;
    return true;
}

static void print_queue(const PriorityQueue *queue)
{
    PriorityQueueMessage message;
    size_t index;

    if (priority_queue_is_empty(queue)) {
        puts("Очередь пуста.");
        return;
    }

    puts("\nТекущая очередь (от наивысшего приоритета к низшему):");
    for (index = 0; index < priority_queue_size(queue); index++) {
        if (priority_queue_get_at(queue, index, &message)) {
            printf("%3u | %s\n", (unsigned int)message.priority,
                   message.text);
        }
    }
}

static void print_extraction_result(bool found,
                                    const PriorityQueueMessage *message)
{
    if (found) {
        printf("Извлечено сообщение (приоритет %u): %s\n",
               (unsigned int)message->priority, message->text);
    } else {
        puts("Подходящее сообщение не найдено. Очередь не изменена.");
    }
}

static void print_menu(void)
{
    puts("\nВыберите операцию:");
    puts("1. Извлечь первое сообщение (максимальный приоритет)");
    puts("2. Извлечь сообщение с указанным приоритетом");
    puts("3. Извлечь сообщение с наименьшим приоритетом, но не ниже заданного");
    puts("4. Добавить сообщение вручную");
    puts("5. Показать текущую очередь");
    puts("0. Завершить программу");
}

static void add_manual_message(PriorityQueue *queue)
{
    char text[PQ_MESSAGE_MAX + 2];
    int priority;

    if (!read_integer("Приоритет (0-255): ", PQ_MIN_PRIORITY,
                      PQ_MAX_PRIORITY, &priority)) {
        return;
    }

    if (!read_line("Текст сообщения: ", text, sizeof(text)) ||
        text[0] == '\0' || strlen(text) > PQ_MESSAGE_MAX) {
        puts("Текст пустой или слишком длинный. Сообщение не добавлено.");
        return;
    }

    if (priority_queue_enqueue(queue, priority, text)) {
        puts("Сообщение добавлено в очередь.");
    } else {
        puts("Не удалось добавить сообщение.");
    }
}

static void run_menu(PriorityQueue *queue)
{
    PriorityQueueMessage message;
    int choice;
    int priority;

    for (;;) {
        printf("\nСообщений в очереди: %zu\n", priority_queue_size(queue));
        print_menu();

        if (!read_integer("Ваш выбор: ", 0, 5, &choice)) {
            continue;
        }

        switch (choice) {
        case 1:
            print_extraction_result(priority_queue_dequeue(queue, &message),
                                    &message);
            break;
        case 2:
            if (read_integer("Точный приоритет (0-255): ", PQ_MIN_PRIORITY,
                             PQ_MAX_PRIORITY, &priority)) {
                print_extraction_result(
                    priority_queue_dequeue_priority(queue, priority, &message),
                    &message);
            }
            break;
        case 3:
            if (read_integer("Нижняя граница приоритета (0-255): ",
                             PQ_MIN_PRIORITY, PQ_MAX_PRIORITY, &priority)) {
                print_extraction_result(
                    priority_queue_dequeue_at_least(queue, priority, &message),
                    &message);
            }
            break;
        case 4:
            add_manual_message(queue);
            break;
        case 5:
            print_queue(queue);
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}

int main(int argc, char *argv[])
{
    PriorityQueue queue;
    size_t message_count;
    struct timespec current_time;
    uint32_t seed;

    if (argc != 2 || !parse_message_count(argv[1], &message_count)) {
        fprintf(stderr, "Использование: %s <количество_сообщений>\n", argv[0]);
        fprintf(stderr, "Количество: от 0 до %d.\n", MAX_INITIAL_MESSAGES);
        return EXIT_FAILURE;
    }

    timespec_get(&current_time, TIME_UTC);
    seed = (uint32_t)current_time.tv_sec ^ (uint32_t)current_time.tv_nsec;

    priority_queue_init(&queue);

    if (!message_generator_generate(&queue, message_count, seed)) {
        fprintf(stderr, "Не удалось сгенерировать все сообщения.\n");
        priority_queue_clear(&queue);
        return EXIT_FAILURE;
    }

    puts("ПРИОРИТЕТНАЯ ОЧЕРЕДЬ СЛУЧАЙНЫХ СООБЩЕНИЙ");
    printf("Сгенерировано сообщений: %zu\n", message_count);
    puts("Приоритеты случайные: от 0 до 255. Чем больше число, тем выше приоритет.");
    print_queue(&queue);
    run_menu(&queue);

    priority_queue_clear(&queue);
    puts("\nОчередь очищена. Программа завершена.");
    return EXIT_SUCCESS;
}
