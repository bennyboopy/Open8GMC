CFLAGS ?= -O2 -g
VLE_PREFIX ?= powerpc-eabivle-
TEST_FLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -UNDEBUG
TEST_BINARIES = build/test_firmware build/test_etpu build/test_pressure build/test_trigger build/test_multiair build/test_engine_math build/test_torque build/test_throttle build/test_supervision

.PHONY: all test clean
all: $(TEST_BINARIES)

test: $(TEST_BINARIES)
	./build/test_firmware
	./build/test_etpu
	./build/test_pressure
	./build/test_trigger
	./build/test_multiair
	./build/test_engine_math
	./build/test_torque
	./build/test_throttle
	./build/test_supervision

build/test_firmware: src/firmware.c tests/test_firmware.c include/open8gmc/firmware.h Makefile
build/test_etpu: src/etpu.c tests/test_etpu.c include/open8gmc/etpu.h Makefile

build/test_pressure: src/pressure.c tests/test_pressure.c include/open8gmc/pressure.h Makefile

build/test_trigger: src/trigger.c tests/test_trigger.c include/open8gmc/trigger.h Makefile

build/test_multiair: LDLIBS += -lm
build/test_multiair: src/multiair.c src/firmware.c src/etpu.c src/trigger.c tests/test_multiair.c \
                     include/open8gmc/multiair.h include/open8gmc/firmware.h \
                     include/open8gmc/etpu.h include/open8gmc/trigger.h Makefile

build/test_engine_math: LDLIBS += -lm
build/test_engine_math: src/engine_math.c tests/test_engine_math.c include/open8gmc/engine_math.h Makefile

build/test_torque: LDLIBS += -lm
build/test_torque: src/torque.c src/engine_math.c tests/test_torque.c include/open8gmc/torque.h include/open8gmc/engine_math.h Makefile

build/test_throttle: LDLIBS += -lm
build/test_throttle: src/throttle.c src/firmware.c tests/test_throttle.c include/open8gmc/throttle.h include/open8gmc/firmware.h Makefile

build/test_supervision: src/supervision.c src/firmware.c tests/test_supervision.c include/open8gmc/supervision.h include/open8gmc/firmware.h Makefile

$(TEST_BINARIES):
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) -Iinclude $(filter %.c,$^) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	rm -f $(TEST_BINARIES)

.PHONY: qualify-vle
qualify-vle:
	python3 tools/vle_qualify.py --tool-dir "$(VLE_TOOL_DIR)" --prefix "$(VLE_PREFIX)" $(VLE_ABI_ARGS)
