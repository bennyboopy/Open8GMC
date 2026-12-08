CFLAGS ?= -O2 -g
TEST_FLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -UNDEBUG
TEST_BINARY = build/test_firmware
SOURCES = src/firmware.c tests/test_firmware.c
HEADERS = include/open8gmc/firmware.h

.PHONY: all test clean
all: $(TEST_BINARY)

test: $(TEST_BINARY)
	./$(TEST_BINARY)

$(TEST_BINARY): $(SOURCES) $(HEADERS) Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) -Iinclude $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	rm -f $(TEST_BINARY)
