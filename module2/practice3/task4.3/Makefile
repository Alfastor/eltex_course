CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS = -Iinclude -Ithird_party/Unity/src

TARGET = phonebook
UNIT_TEST = tests/unit_test
UNITY_DIR = third_party/Unity/src
UNITY_SOURCE = $(UNITY_DIR)/unity.c
APP_SOURCES = src/main.c src/contact_tree.c
TEST_SOURCES = tests/unit_test.c src/contact_tree.c $(UNITY_SOURCE)

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(APP_SOURCES) include/contact_tree.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(APP_SOURCES) -o $@

$(UNIT_TEST): $(TEST_SOURCES) include/contact_tree.h $(UNITY_DIR)/unity.h $(UNITY_DIR)/unity_internals.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_SOURCES) -o $@

test: $(UNIT_TEST)
	./$(UNIT_TEST)

clean:
	rm -f $(TARGET) $(UNIT_TEST)
