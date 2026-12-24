CFLAGS ?= -O2 -g
TEST_FLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -UNDEBUG
TEST_BINARIES = build/test_firmware build/test_etpu

.PHONY: all test clean
all: $(TEST_BINARIES)

test: $(TEST_BINARIES)
	./build/test_firmware
	./build/test_etpu

build/test_firmware: src/firmware.c tests/test_firmware.c include/open8gmc/firmware.h Makefile
build/test_etpu: src/etpu.c tests/test_etpu.c include/open8gmc/etpu.h Makefile

$(TEST_BINARIES):
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) -Iinclude $(filter %.c,$^) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	rm -f $(TEST_BINARIES)
