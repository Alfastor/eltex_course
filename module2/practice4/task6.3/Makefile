CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS = -Iinclude
LDFLAGS =
LDLIBS = -ldl
PLUGIN_LDLIBS = -lm

TARGET = calculator
TEST_TARGET = test_runner
BUILD_DIR = build
PLUGIN_DIR = plugins
PLUGIN_SOURCE_DIR = $(PLUGIN_DIR)/src
PLUGIN_MANIFEST_DIR = $(PLUGIN_DIR)/manifests
UNITY_DIR = third_party/Unity/src

CORE_SOURCES = src/main.c src/input.c src/tokenizer.c src/parser.c \
               src/calculator.c src/plugin_manager.c
CORE_OBJECTS = $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(CORE_SOURCES))
PLUGIN_SOURCES = $(wildcard $(PLUGIN_SOURCE_DIR)/*.c)
PLUGIN_NAMES = $(basename $(notdir $(PLUGIN_SOURCES)))
PLUGIN_LIBS = $(addprefix $(PLUGIN_DIR)/,$(addsuffix .so,$(PLUGIN_NAMES)))
TEST_OBJECTS = $(BUILD_DIR)/test_calc.o $(BUILD_DIR)/tokenizer.o \
               $(BUILD_DIR)/parser.o $(BUILD_DIR)/calculator.o \
               $(BUILD_DIR)/plugin_manager.o $(BUILD_DIR)/unity.o

all: $(TARGET) $(PLUGIN_LIBS)

$(TARGET): $(CORE_OBJECTS) | $(PLUGIN_LIBS)
	$(CC) $(LDFLAGS) -o $@ $(CORE_OBJECTS) $(LDLIBS)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(PLUGIN_DIR)/%.so: $(PLUGIN_SOURCE_DIR)/%.c include/plugin_api.h | $(PLUGIN_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -o $@ $(PLUGIN_LDLIBS)

$(PLUGIN_DIR):
	mkdir -p $(PLUGIN_DIR)

$(BUILD_DIR)/test_calc.o: tests/test_calc.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -I$(UNITY_DIR) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/unity.o: $(UNITY_DIR)/unity.c | $(BUILD_DIR)
	$(CC) -I$(UNITY_DIR) $(CFLAGS) -c $< -o $@

$(TEST_TARGET): $(TEST_OBJECTS) $(PLUGIN_LIBS)
	$(CC) $(LDFLAGS) -o $@ $(TEST_OBJECTS) $(LDLIBS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

run: all
	./$(TARGET) ./$(PLUGIN_DIR)

clean:
	rm -rf $(BUILD_DIR) $(TARGET) $(TEST_TARGET) $(PLUGIN_LIBS)

.PHONY: all test run clean
