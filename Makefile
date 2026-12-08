CC      := gcc
LD      := ld
QEMU    ?= qemu-system-i386
NM      := nm
BUILD   := build
VERSION := 0.9.0
DISTDIR := dist/meowos-$(VERSION)

HOST_IP ?= $(shell ip -4 -o addr show scope global 2>/dev/null | awk 'NR==1{split($$4,a,"/"); print a[1]}')
ifeq ($(HOST_IP),)
HOST_IP := 10.0.2.2
endif
OPT     ?= -O3 -march=i686 -mtune=generic -fomit-frame-pointer
CFLAGS  := -m32 -std=gnu11 -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables \
           -fno-unwind-tables -mno-sse -mno-mmx -mno-80387 $(OPT) \
           -MMD -MP -Wall -Wextra -Iinclude \
           -DNET_HOST_0=$(word 1,$(subst ., ,$(HOST_IP))) \
           -DNET_HOST_1=$(word 2,$(subst ., ,$(HOST_IP))) \
           -DNET_HOST_2=$(word 3,$(subst ., ,$(HOST_IP))) \
           -DNET_HOST_3=$(word 4,$(subst ., ,$(HOST_IP)))
LDFLAGS := -m elf_i386 -T linker.ld -nostdlib

SRCS_C := kernel/kmain.c kernel/console.c kernel/kstring.c kernel/heap.c \
          kernel/gdt.c kernel/idt.c kernel/pic.c kernel/isr.c \
          kernel/timer.c kernel/keyboard.c kernel/input.c kernel/fs.c \
          kernel/shell.c kernel/pkg.c kernel/video.c kernel/fwcfg.c kernel/net.c kernel/audio.c kernel/tube.c kernel/ata.c kernel/diskfs.c lang/value.c lang/lexer.c lang/parser.c lang/interp.c
SRCS_S := boot/boot.S boot/isr.S

OBJS := $(patsubst %.c,$(BUILD)/%.o,$(SRCS_C)) \
        $(patsubst %.S,$(BUILD)/%.o,$(SRCS_S))
DEPS := $(patsubst %.c,$(BUILD)/%.d,$(SRCS_C))

QEMUFLAGS ?= -m 64M -display none -serial stdio -monitor none -no-reboot
DATA ?= $(BUILD)/meowdata.img
VIDEO ?= /tmp/meow.mwv
AUDIODEV ?= -audiodev wav,id=snd0,path=/tmp/meow-audio.wav
QEMU_EXTRA ?=

.PHONY: all run run-kernel run-video run-net run-img img data iso clean test test-persist check bench release debug dist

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

run: $(BUILD)/meowos.img $(DATA)
	$(QEMU) $(QEMUFLAGS) $(QEMU_EXTRA) -drive file=$<,format=raw,if=ide -boot c \
		-drive file=$(DATA),format=raw,if=ide,index=1

run-kernel: $(BUILD)/meowos.elf
	$(QEMU) $(QEMUFLAGS) $(QEMU_EXTRA) -kernel $<

run-video: $(BUILD)/meowos.img $(DATA)
	$(QEMU) $(QEMUFLAGS) $(QEMU_EXTRA) -drive file=$<,format=raw,if=ide -boot c \
		-drive file=$(DATA),format=raw,if=ide,index=1 \
		-fw_cfg name=opt/meow/video,file=$(VIDEO) \
		$(AUDIODEV) -device sb16,audiodev=snd0

run-net: $(BUILD)/meowos.img $(DATA)
	$(QEMU) $(QEMUFLAGS) $(QEMU_EXTRA) -drive file=$<,format=raw,if=ide -boot c \
		-drive file=$(DATA),format=raw,if=ide,index=1 \
		-netdev user,id=n0,hostfwd=udp:127.0.0.1:1234-10.0.2.15:12345 \
		-device rtl8139,netdev=n0

data: $(DATA)

$(DATA):
	@mkdir -p $(dir $@)
	truncate -s 8M $@
	@echo "built $@"

img: $(BUILD)/meowos.img

$(BUILD)/mbr.o: boot/mbr.S
	@mkdir -p $(dir $@)
	$(CC) -m32 -c $< -o $@

$(BUILD)/mbr.elf: $(BUILD)/mbr.o
	$(LD) -m elf_i386 -Ttext 0x7C00 -e _start -o $@ $<

$(BUILD)/mbr.bin: $(BUILD)/mbr.elf
	objcopy -O binary $< $@
	@test $$(stat -c%s $@) -eq 512 || { echo "mbr must be 512 bytes"; exit 1; }

$(BUILD)/stage2.o: boot/stage2.S $(BUILD)/meowos.elf
	@mkdir -p $(dir $@)
	@entry=$$($(NM) $(BUILD)/meowos.elf | awk '$$3=="_start"{print $$1}'); \
	$(CC) -m32 -DKERNEL_ENTRY=$$(printf '0x%x' $$((0x$$entry - 0x100000))) -c $< -o $@

$(BUILD)/stage2.elf: $(BUILD)/stage2.o
	$(LD) -m elf_i386 -Ttext 0x8000 -e _start2 -o $@ $<

$(BUILD)/stage2.bin: $(BUILD)/stage2.elf
	objcopy -O binary $< $@
	@test $$(stat -c%s $@) -le 8192 || { echo "stage2 too large"; exit 1; }

$(BUILD)/meowos.bin: $(BUILD)/meowos.elf
	objcopy -O binary $< $@
	@test $$(stat -c%s $@) -le 131072 || { echo "kernel binary too large"; exit 1; }

$(BUILD)/meowos.img: $(BUILD)/mbr.bin $(BUILD)/stage2.bin $(BUILD)/meowos.bin
	cp $(BUILD)/mbr.bin $@
	dd if=$(BUILD)/stage2.bin of=$@ bs=512 seek=1 conv=notrunc status=none
	dd if=$(BUILD)/meowos.bin of=$@ bs=512 seek=17 conv=notrunc status=none
	truncate -s 139776 $@
	@echo "built $@"

iso: $(BUILD)/meowos.elf
	@command -v grub-mkrescue >/dev/null 2>&1 || { echo "need grub-mkrescue"; exit 1; }
	@command -v xorriso >/dev/null 2>&1 || { echo "need xorriso"; exit 1; }
	@command -v mformat >/dev/null 2>&1 || { echo "need mtools (mformat)"; exit 1; }
	@mkdir -p $(BUILD)/iso/boot/grub
	cp $(BUILD)/meowos.elf $(BUILD)/iso/boot/meowos.elf
	printf 'set timeout=3\nset default=0\nmenuentry "MeowOS 0.9 (live)" {\n  multiboot /boot/meowos.elf\n  boot\n}\nmenuentry "Reboot" {\n  reboot\n}\n' \
		> $(BUILD)/iso/boot/grub/grub.cfg
	grub-mkrescue -o $(BUILD)/meowos.iso $(BUILD)/iso
	@echo "built $(BUILD)/meowos.iso"

test: $(BUILD)/meowos.img
	bash tests/smoke.sh

bench: $(BUILD)/meowos.img
	python3 tests/bench.py

test-persist: $(BUILD)/meowos.img
	bash tests/persist.sh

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
	$(MAKE) img
	rm -rf $(DISTDIR)
	mkdir -p $(DISTDIR)/docs $(DISTDIR)/examples
	cp $(BUILD)/meowos.img $(DISTDIR)/meowos-$(VERSION).img
	cp $(BUILD)/meowos.elf $(DISTDIR)/meowos-$(VERSION).elf
	cp README.md LICENSE VERSION $(DISTDIR)/
	cp docs/*.md $(DISTDIR)/docs/
	cp examples/* $(DISTDIR)/examples/
	printf 'version=%s\ndate=%s\ncompiler=%s\n' "$(VERSION)" "$$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$$($(CC) --version | head -1)" > $(DISTDIR)/BUILDINFO
	cd $(DISTDIR) && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
	tar --exclude=build --exclude=.git --exclude=dist -czf dist/meowos-$(VERSION)-src.tar.gz .
	@echo "built $(DISTDIR)/meowos-$(VERSION).img"
	@echo "built dist/meowos-$(VERSION)-src.tar.gz"

clean:
	rm -rf $(BUILD) dist
