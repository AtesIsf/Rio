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
LD            := $(CROSS_COMPILE)ld
OBJCOPY       := $(CROSS_COMPILE)objcopy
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

# User code is partially linked into one blob whose symbols are all made
# local except these, so user and kernel names never clash. The blob path
# still matches linker.ld's */user/?* patterns.
USER_OBJS     := $(filter $(BIN_DIR)/user/%,$(OBJS))
KERN_OBJS     := $(filter-out $(BIN_DIR)/user/%,$(OBJS))
USER_BLOB     := $(BIN_DIR)/user/blob.o
USER_GLOBALS  := init user_proc_exit

TEST_SRCS     := $(shell find test -name '*.c' 2>/dev/null)
TEST_ALL_OBJS := $(patsubst test/%.c,$(BIN_DIR)/test/%.o,$(TEST_SRCS))
# test/kmain.c and test/init.c replace the real kmain and init
TEST_USER_OBJS := $(filter-out %/user/init.o,$(USER_OBJS)) \
                  $(filter $(BIN_DIR)/test/user/%,$(TEST_ALL_OBJS))
TEST_USER_BLOB := $(BIN_DIR)/test/user/blob.o
TEST_USER_GLOBALS := user_proc_exit ufix_text ufix_bump ufix_poke \
                     g_ufix_data
TEST_OBJS     := $(filter-out %/core/kmain.o,$(KERN_OBJS)) \
                 $(filter-out $(BIN_DIR)/test/user/%,$(TEST_ALL_OBJS)) \
                 $(TEST_USER_BLOB)

.PHONY: all build run test test-build clean

all build: $(TARGET)

$(TARGET): $(KERN_OBJS) $(USER_BLOB) linker.ld
	$(CC) $(LDFLAGS) $(KERN_OBJS) $(USER_BLOB) -o $@ $(LDLIBS)

test-build: $(TEST_TARGET)

$(TEST_TARGET): $(TEST_OBJS) linker.ld
	$(CC) $(LDFLAGS) $(TEST_OBJS) -o $@ $(LDLIBS)

$(USER_BLOB): $(USER_OBJS)
$(USER_BLOB): GLOBALS := $(USER_GLOBALS)
$(TEST_USER_BLOB): $(TEST_USER_OBJS)
$(TEST_USER_BLOB): GLOBALS := $(TEST_USER_GLOBALS)

$(USER_BLOB) $(TEST_USER_BLOB):
	$(LD) -r $^ -o $@.r
	$(OBJCOPY) $(addprefix -G ,$(GLOBALS)) $@.r $@
	@rm -f $@.r

$(BIN_DIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BIN_DIR)/%.o: src/%.s
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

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
