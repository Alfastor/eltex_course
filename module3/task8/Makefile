CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS = -Iinclude -Ithird_party/Unity/src

TARGET = udp_sniffer
UNIT_TEST = tests/unit_test
UNITY_DIR = third_party/Unity/src
UNITY_SOURCE = $(UNITY_DIR)/unity.c

APP_SOURCES = src/main.c src/capture.c src/protocol.c
TEST_SOURCES = tests/unit_test.c src/capture.c src/protocol.c $(UNITY_SOURCE)

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(APP_SOURCES) include/capture.h include/protocol.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(APP_SOURCES) -o $@

$(UNIT_TEST): $(TEST_SOURCES) include/capture.h include/protocol.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_SOURCES) -o $@

test: $(UNIT_TEST)
	./$(UNIT_TEST)

clean:
	rm -f $(TARGET) $(UNIT_TEST)
