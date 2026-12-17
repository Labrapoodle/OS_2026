CC ?= gcc
CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror -O2 -g

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

SRC_DIR = src
TEST_DIR = tests
BUILD_DIR = build

TEST_SOURCES = $(wildcard $(TEST_DIR)/test_*.c)
TEST_BINARIES = $(patsubst $(TEST_DIR)/%.c,$(BUILD_DIR)/%,$(TEST_SOURCES))
FORMAT_FILES = $(wildcard $(SRC_DIR)/*.c $(SRC_DIR)/*.h $(TEST_DIR)/*.c $(TEST_DIR)/*.h)

obj-m += hello_world.o
obj-m += rwlock_str_dev.o

.PHONY: build test lint format format-check clean

build:
	@mkdir -p $(BUILD_DIR)
	@if [ -f "$(KDIR)/Makefile" ]; then \
		$(MAKE) -C $(KDIR) M=$(PWD)/$(SRC_DIR) LLVM=1 modules && \
		cp $(SRC_DIR)/*.ko $(BUILD_DIR)/; \
	else \
		echo "Kernel headers not found at $(KDIR), skipping .ko build"; \
	fi

test: $(TEST_BINARIES)
	@for test_binary in $^; do \
		echo "== $$test_binary"; \
		./$$test_binary || exit 1; \
	done

$(BUILD_DIR)/test_%: $(TEST_DIR)/test_%.c $(SRC_DIR)/rwlock_str_dev.h
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(SRC_DIR) -I$(TEST_DIR) $< -o $@

lint:
	cppcheck --enable=warning,style,performance,portability --std=c11 \
		--error-exitcode=1 --inline-suppr --suppress=missingIncludeSystem \
		-I$(SRC_DIR) -I$(TEST_DIR) $(SRC_DIR) $(TEST_DIR)
	clang-tidy $(TEST_SOURCES) -- $(CFLAGS) -I$(SRC_DIR) -I$(TEST_DIR)

format:
	clang-format -i $(FORMAT_FILES)

format-check:
	clang-format --dry-run --Werror $(FORMAT_FILES)

clean:
	rm -rf $(BUILD_DIR)
	$(MAKE) -C $(KDIR) M=$(PWD)/$(SRC_DIR) clean 2>/dev/null || true
	rm -f $(SRC_DIR)/*.ko $(SRC_DIR)/*.o $(SRC_DIR)/*.mod $(SRC_DIR)/*.mod.c \
		$(SRC_DIR)/Module.symvers $(SRC_DIR)/modules.order $(SRC_DIR)/.*.cmd