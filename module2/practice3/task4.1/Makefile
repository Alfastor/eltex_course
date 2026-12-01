CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror

CPPFLAGS = -Iinclude -Ithird_party/Unity/src

TARGET = phonebook
UNIT_TEST = tests/unit_test

UNITY_DIR = third_party/Unity/src
UNITY_SOURCE = $(UNITY_DIR)/unity.c

APP_SOURCES = src/main.c src/phonebook.c
LIB_SOURCE = src/phonebook.c
HEADER = include/phonebook.h

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(APP_SOURCES) $(HEADER)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(APP_SOURCES) -o $@

$(UNIT_TEST): tests/unit_test.c $(LIB_SOURCE) $(HEADER) $(UNITY_SOURCE)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/unit_test.c $(LIB_SOURCE) $(UNITY_SOURCE) -o $@

test: $(UNIT_TEST)
	./$(UNIT_TEST)

clean:
	rm -f $(TARGET) $(UNIT_TEST)