CC ?= gcc
CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror -O2 -g -pthread

SRC_DIR = src
TEST_DIR = tests
BUILD_DIR = build

ALL_SOURCES = $(wildcard $(SRC_DIR)/*.c)
LIB_SOURCES = $(filter-out $(SRC_DIR)/task%.c,$(ALL_SOURCES))
HEADERS = $(wildcard $(SRC_DIR)/*.h)

PROGRAMS = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%,$(wildcard $(SRC_DIR)/task*.c))
TEST_SOURCES = $(wildcard $(TEST_DIR)/test_*.c)
TEST_BINARIES = $(patsubst $(TEST_DIR)/%.c,$(BUILD_DIR)/%,$(TEST_SOURCES))
FORMAT_FILES = $(wildcard $(SRC_DIR)/*.c $(SRC_DIR)/*.h $(TEST_DIR)/*.c $(TEST_DIR)/*.h)

.PHONY: build test lint format format-check clean

build: $(PROGRAMS)

$(PROGRAMS): $(BUILD_DIR)/%: $(SRC_DIR)/%.c $(LIB_SOURCES) $(HEADERS)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(SRC_DIR) $< $(LIB_SOURCES) -o $@

test: $(TEST_BINARIES)
	@for test_binary in $^; do \
		echo "== $$test_binary"; \
		./$$test_binary || exit 1; \
	done

$(TEST_BINARIES): $(BUILD_DIR)/%: $(TEST_DIR)/%.c $(LIB_SOURCES) $(HEADERS) $(TEST_DIR)/test_support.h
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(SRC_DIR) -I$(TEST_DIR) $< $(LIB_SOURCES) -o $@

lint:
	cppcheck --enable=warning,style,performance,portability --std=c11 \
		--error-exitcode=1 --inline-suppr --suppress=missingIncludeSystem \
		-I$(SRC_DIR) -I$(TEST_DIR) $(SRC_DIR) $(TEST_DIR)
	clang-tidy $(ALL_SOURCES) $(TEST_SOURCES) -- $(CFLAGS) -I$(SRC_DIR) -I$(TEST_DIR)

format:
	clang-format -i $(FORMAT_FILES)

format-check:
	clang-format --dry-run --Werror $(FORMAT_FILES)

clean:
	rm -rf $(BUILD_DIR)