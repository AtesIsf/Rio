# Outside the container, every target is forwarded into it.
# The Dockerfile sets RIO_CONTAINER so the real rules run inside.
ifndef RIO_CONTAINER

CONTAINER_ENGINE ?= $(shell command -v podman 2>/dev/null \
                      || command -v docker 2>/dev/null)
CONTAINER_IMAGE  ?= rio
CONTAINER_RUN    := $(CONTAINER_ENGINE) run --rm -v $$(pwd):/rio
CHECK_ENGINE     := @if [ -z "$(CONTAINER_ENGINE)" ]; then \
                      echo "Error: podman/docker not found" >&2; exit 1; fi

.PHONY: all build run test test-build clean image

all: build

image:
	$(CHECK_ENGINE)
	$(CONTAINER_ENGINE) build -t $(CONTAINER_IMAGE) .

run:
	$(CHECK_ENGINE)
	$(CONTAINER_RUN) -it $(CONTAINER_IMAGE) make run

build test test-build clean:
	$(CHECK_ENGINE)
	$(CONTAINER_RUN) $(CONTAINER_IMAGE) make $@

else

CROSS_COMPILE ?= riscv64-unknown-elf-
CC            := $(CROSS_COMPILE)gcc
AS            := $(CROSS_COMPILE)as
QEMU          := qemu-system-riscv64

CFLAGS        ?= -Wall -Wextra -Werror -mcmodel=medany -ffreestanding \
                 -std=c23 -Iinclude
ASFLAGS       ?= --fatal-warnings
LDFLAGS       ?= -T linker.ld -nostdlib
LDLIBS        ?= -lgcc

TARGET        := rio.elf
TEST_TARGET   := rio-test.elf
BIN_DIR       := bin

C_SRCS        := $(shell find src -name '*.c')
ASM_SRCS      := $(shell find src -name '*.s')
C_OBJS        := $(patsubst src/%.c,$(BIN_DIR)/%.o,$(C_SRCS))
ASM_OBJS      := $(patsubst src/%.s,$(BIN_DIR)/%.o,$(ASM_SRCS))
OBJS          := $(ASM_OBJS) $(C_OBJS)

TEST_SRCS     := $(shell find test -name '*.c' 2>/dev/null)
# the test image rebuilds src with -DTESTING into its own object tree
TEST_C_OBJS   := $(patsubst src/%.c,$(BIN_DIR)/testing/%.o,$(C_SRCS))
# test/init.c replaces the real init process in the test build
TEST_OBJS     := $(ASM_OBJS) \
                 $(filter-out $(BIN_DIR)/testing/user/init.o,$(TEST_C_OBJS)) \
                 $(patsubst test/%.c,$(BIN_DIR)/test/%.o,$(TEST_SRCS))

.PHONY: all build run test test-build clean

all build: $(TARGET)

$(TARGET): $(OBJS) linker.ld
	$(CC) $(LDFLAGS) $(OBJS) -o $@ $(LDLIBS)

test-build: $(TEST_TARGET)

$(TEST_TARGET): $(TEST_OBJS) linker.ld
	$(CC) $(LDFLAGS) $(TEST_OBJS) -o $@ $(LDLIBS)

$(BIN_DIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BIN_DIR)/%.o: src/%.s
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

$(BIN_DIR)/testing/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DTESTING -MMD -MP -c $< -o $@

$(BIN_DIR)/test/%.o: test/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Itest -MMD -MP -c $< -o $@

run: $(TARGET)
	$(QEMU) -machine virt -bios none -kernel $(TARGET) -serial mon:stdio

test: $(TEST_TARGET)
	timeout -k 5 60 $(QEMU) -machine virt -bios none \
	    -kernel $(TEST_TARGET) -serial mon:stdio -nographic

clean:
	rm -f $(TARGET) $(TEST_TARGET)
	rm -rf $(BIN_DIR)/*

-include $(C_OBJS:.o=.d) $(TEST_C_OBJS:.o=.d) \
         $(patsubst test/%.c,$(BIN_DIR)/test/%.d,$(TEST_SRCS))

endif
