CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS = -D_POSIX_C_SOURCE=200809L -Iinclude -Ithird_party/Unity/src
LDFLAGS =

BUILD_DIR = build
UNITY_DIR = third_party/Unity/src
UNITY_SOURCE = $(UNITY_DIR)/unity.c
HEADERS = $(wildcard include/*.h) $(UNITY_DIR)/unity.h $(UNITY_DIR)/unity_internals.h

COMMON_SOURCES = src/protocol.c src/byte_queue.c src/file_transfer.c src/chat_rules.c src/heartbeat.c
SERVER_TARGET = chat_server
CLIENT_TARGET = chat_client
UNIT_TEST = tests/unit_test

.PHONY: all clean test prepare_test_clients

all: $(SERVER_TARGET) $(CLIENT_TARGET) prepare_test_clients

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(SERVER_TARGET): src/server_main.c src/server.c $(COMMON_SOURCES) $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) src/server_main.c src/server.c $(COMMON_SOURCES) $(LDFLAGS) -o $@

$(CLIENT_TARGET): src/client_main.c src/client.c $(COMMON_SOURCES) $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) src/client_main.c src/client.c $(COMMON_SOURCES) $(LDFLAGS) -o $@

prepare_test_clients: $(CLIENT_TARGET)
	mkdir -p user_test1 user_test2
	cp $(CLIENT_TARGET) user_test1/$(CLIENT_TARGET)
	cp $(CLIENT_TARGET) user_test2/$(CLIENT_TARGET)

$(UNIT_TEST): tests/unit_test.c $(COMMON_SOURCES) $(UNITY_SOURCE) $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/unit_test.c $(COMMON_SOURCES) $(UNITY_SOURCE) $(LDFLAGS) -o $@

clean:
	rm -rf $(BUILD_DIR) $(SERVER_TARGET) $(CLIENT_TARGET) $(UNIT_TEST)
	rm -f user_test1/$(CLIENT_TARGET) user_test2/$(CLIENT_TARGET)
	rmdir user_test1 user_test2 2>/dev/null || true

test: all $(UNIT_TEST)
	./$(UNIT_TEST)
