#include "message_generator.h"

#include <stdio.h>

static uint32_t next_random(uint32_t *state)
{
    uint32_t value = *state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;

    return value;
}

bool message_generator_generate(PriorityQueue *queue, size_t count,
                                uint32_t seed)
{
    static const char *templates[] = {
        "Плановая проверка состояния системы",
        "Получено новое сетевое сообщение",
        "Предупреждение о загрузке процессора",
        "Ошибка чтения входных данных",
        "Запрос на обновление конфигурации",
        "Служебная запись журнала",
        "Обнаружено изменение подключения",
        "Завершена фоновая операция",
        "Требуется обработка события",
        "Проверка доступности узла"
    };
    const size_t template_count = sizeof(templates) / sizeof(templates[0]);
    uint32_t state = seed == 0 ? UINT32_C(0x6D2B79F5) : seed;
    size_t index;

    if (queue == NULL) {
        return false;
    }

    for (index = 0; index < count; index++) {
        uint32_t random_value = next_random(&state);
        unsigned int priority = (unsigned int)(random_value & UINT32_C(0xFF));
        const char *description =
            templates[(random_value >> 8) % template_count];
        char text[PQ_MESSAGE_MAX + 1];
        int written = snprintf(text, sizeof(text), "Сообщение №%zu: %s",
                               index + 1, description);

        if (written < 0 || (size_t)written >= sizeof(text) ||
            !priority_queue_enqueue(queue, (int)priority, text)) {
            return false;
        }
    }

    return true;
}
