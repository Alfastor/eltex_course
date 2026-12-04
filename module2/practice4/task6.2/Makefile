CC := gcc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude -Ithird_party/Unity/src
PICFLAGS := -fPIC
SHARED_LDFLAGS := -shared -Wl,-soname,libcontacts.so
RPATH_FLAGS := -Wl,-rpath,'$$ORIGIN/lib'

LIB := lib/libcontacts.so
LIB_OBJECT := build/contacts.o
APP_OBJECT := build/main.o
APP := phonebook

UNITY_SOURCE := third_party/Unity/src/unity.c
UNITY_OBJECT := build/unity.o
TEST_OBJECT := build/unit_test.o
TEST_APP := unit_tests

.PHONY: all test check clean rebuild

all: $(APP)

$(LIB): $(LIB_OBJECT) | lib
	$(CC) $(SHARED_LDFLAGS) -o $@ $^

$(LIB_OBJECT): src/contacts.c include/contacts.h | build lib
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PICFLAGS) -c $< -o $@

$(APP_OBJECT): src/main.c include/contacts.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(APP): $(APP_OBJECT) $(LIB)
	$(CC) $(CFLAGS) $(APP_OBJECT) -Llib -lcontacts $(RPATH_FLAGS) -o $@

$(UNITY_OBJECT): $(UNITY_SOURCE) third_party/Unity/src/unity.h \
                 third_party/Unity/src/unity_internals.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $(UNITY_SOURCE) -o $@

$(TEST_OBJECT): tests/unit_test.c include/contacts.h \
                third_party/Unity/src/unity.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(TEST_APP): $(TEST_OBJECT) $(UNITY_OBJECT) $(LIB)
	$(CC) $(CFLAGS) $(TEST_OBJECT) $(UNITY_OBJECT) -Llib -lcontacts \
		$(RPATH_FLAGS) -o $@

test: $(TEST_APP)
	./$(TEST_APP)

check: test

build lib:
	mkdir -p $@

rebuild: clean all

clean:
	rm -rf build $(APP) $(TEST_APP) $(LIB) lib/libcontacts.a
