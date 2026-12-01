CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS ?= -Iinclude

TARGET = priority_queue
UNIT_TEST = tests/unit_test
UNITY_DIR = third_party/Unity/src
UNITY_SOURCE = $(UNITY_DIR)/unity.c
UNITY_HEADERS = $(UNITY_DIR)/unity.h $(UNITY_DIR)/unity_internals.h
APP_SOURCES = src/main.c src/priority_queue.c src/message_generator.c
LIB_SOURCES = src/priority_queue.c src/message_generator.c

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(APP_SOURCES) include/priority_queue.h include/message_generator.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(APP_SOURCES) -o $@

$(UNIT_TEST): tests/unit_test.c $(LIB_SOURCES) include/priority_queue.h include/message_generator.h $(UNITY_SOURCE) $(UNITY_HEADERS)
	$(CC) $(CPPFLAGS) -I$(UNITY_DIR) $(CFLAGS) tests/unit_test.c $(LIB_SOURCES) $(UNITY_SOURCE) -o $@

test: all $(UNIT_TEST)
	./$(UNIT_TEST)

clean:
	rm -f $(TARGET) $(UNIT_TEST)
