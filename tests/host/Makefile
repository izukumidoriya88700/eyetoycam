CC ?= gcc
ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
BUILD_DIR := /tmp/eyetoycam-host-build
TEST_DIR := /tmp/eyetoycam-host-test
CFLAGS := -std=c99 -Wall -Wextra -Werror -I$(ROOT)/src -DAPP_DIR='"$(TEST_DIR)"'
SOURCES := $(ROOT)/src/settings.c $(ROOT)/src/i18n.c $(ROOT)/src/keyboard.c $(ROOT)/src/avi.c tests/host/test_main.c

.PHONY: test clean

test: $(BUILD_DIR)/test_runner
	rm -rf $(TEST_DIR)
	mkdir -p $(TEST_DIR)/recordings
	$(BUILD_DIR)/test_runner

$(BUILD_DIR)/test_runner: $(SOURCES)
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(SOURCES) -o $@

clean:
	rm -rf $(BUILD_DIR) $(TEST_DIR)
