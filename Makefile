CC      := gcc
LD      := ld
QEMU    ?= qemu-system-i386
BUILD   := build
VERSION := 0.2.0
DISTDIR := dist/meowos-$(VERSION)

OPT     ?= -O3 -march=i686 -mtune=generic -fomit-frame-pointer
CFLAGS  := -m32 -std=gnu11 -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables \
           -fno-unwind-tables -mno-sse -mno-mmx -mno-80387 $(OPT) \
           -Wall -Wextra -Iinclude
LDFLAGS := -m elf_i386 -T linker.ld -nostdlib

SRCS_C := kernel/kmain.c kernel/console.c kernel/kstring.c kernel/heap.c \
          kernel/gdt.c kernel/idt.c kernel/pic.c kernel/isr.c \
          kernel/timer.c kernel/keyboard.c kernel/input.c kernel/fs.c \
          kernel/shell.c kernel/pkg.c lang/value.c lang/lexer.c lang/parser.c lang/interp.c
SRCS_S := boot/boot.S boot/isr.S

OBJS := $(patsubst %.c,$(BUILD)/%.o,$(SRCS_C)) \
        $(patsubst %.S,$(BUILD)/%.o,$(SRCS_S))

QEMUFLAGS ?= -m 64M -display none -serial stdio -monitor none -no-reboot
QEMU_EXTRA ?=

.PHONY: all run iso clean test check bench release debug dist

all: $(BUILD)/meowos.elf

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) -m32 -c $< -o $@

$(BUILD)/meowos.elf: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)
	@echo "built $@"

run: $(BUILD)/meowos.elf
	$(QEMU) $(QEMUFLAGS) $(QEMU_EXTRA) -kernel $<

iso: $(BUILD)/meowos.elf
	@command -v grub-mkrescue >/dev/null 2>&1 || { echo "need grub-mkrescue"; exit 1; }
	@command -v xorriso >/dev/null 2>&1 || { echo "need xorriso"; exit 1; }
	@command -v mformat >/dev/null 2>&1 || { echo "need mtools (mformat)"; exit 1; }
	@mkdir -p $(BUILD)/iso/boot/grub
	cp $(BUILD)/meowos.elf $(BUILD)/iso/boot/meowos.elf
	printf 'set timeout=3\nset default=0\nmenuentry "MeowOS 0.2 (live)" {\n  multiboot /boot/meowos.elf\n  boot\n}\nmenuentry "Reboot" {\n  reboot\n}\n' \
		> $(BUILD)/iso/boot/grub/grub.cfg
	grub-mkrescue -o $(BUILD)/meowos.iso $(BUILD)/iso
	@echo "built $(BUILD)/meowos.iso"

test: $(BUILD)/meowos.elf
	bash tests/smoke.sh

bench: $(BUILD)/meowos.elf
	python3 tests/bench.py

check: $(BUILD)/meowos.elf
	@nm -u $(BUILD)/meowos.elf | grep . && echo "undefined symbols!" || true

release:
	$(MAKE) clean
	$(MAKE) OPT="-O3 -march=i686 -mtune=generic -fomit-frame-pointer" all

debug:
	$(MAKE) clean
	$(MAKE) OPT="-O0 -g" all

dist:
	$(MAKE) release
	$(MAKE) iso
	rm -rf $(DISTDIR)
	mkdir -p $(DISTDIR)/docs $(DISTDIR)/examples
	cp $(BUILD)/meowos.iso $(DISTDIR)/meowos-$(VERSION).iso
	cp $(BUILD)/meowos.elf $(DISTDIR)/meowos-$(VERSION).elf
	cp README.md LICENSE VERSION $(DISTDIR)/
	cp docs/*.md $(DISTDIR)/docs/
	cp examples/* $(DISTDIR)/examples/
	printf 'version=%s\ndate=%s\ncompiler=%s\n' "$(VERSION)" "$$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$$($(CC) --version | head -1)" > $(DISTDIR)/BUILDINFO
	cd $(DISTDIR) && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
	tar --exclude=build --exclude=.git --exclude=dist -czf dist/meowos-$(VERSION)-src.tar.gz .
	@echo "built $(DISTDIR)/meowos-$(VERSION).iso"
	@echo "built dist/meowos-$(VERSION)-src.tar.gz"

clean:
	rm -rf $(BUILD) dist
