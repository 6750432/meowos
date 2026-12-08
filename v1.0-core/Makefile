CC32 := gcc -m32
CC64 := gcc -m64
LD := ld
BUILD := build
CFLAGS64 := -ffreestanding -fno-pie -fno-pic -fno-stack-protector \
            -fno-builtin -mno-red-zone -mno-sse -mno-mmx -mno-80387 \
            -O2 -Wall -Wextra -Iinclude
LDFLAGS64 := -m elf_x86_64 -T linker.ld -nostdlib -z max-page-size=0x1000

.PHONY: all img clean
all: $(BUILD)/meowos64.elf img

$(BUILD)/boot32.o: boot/boot32.S
	@mkdir -p $(BUILD)
	$(CC64) -c $< -o $@

$(BUILD)/entry64.o: boot/entry64.S
	@mkdir -p $(BUILD)
	$(CC64) -c $< -o $@

$(BUILD)/user.bin: user/video.S user/lib.S user/link.ld
	@mkdir -p $(BUILD)
	$(CC64) -c user/video.S -o $(BUILD)/user.o
	$(CC64) -c user/lib.S -o $(BUILD)/lib.o
	$(LD) -m elf_x86_64 -T user/link.ld -nostdlib -o $(BUILD)/user.elf $(BUILD)/user.o $(BUILD)/lib.o
	objcopy -O binary $(BUILD)/user.elf $@

$(BUILD)/exec.bin: user/exec.S user/link.ld
	@mkdir -p $(BUILD)
	$(CC64) -c user/exec.S -o $(BUILD)/exec.o
	$(LD) -m elf_x86_64 -T user/link.ld -nostdlib -o $(BUILD)/exec.elf $(BUILD)/exec.o
	objcopy -O binary $(BUILD)/exec.elf $@

$(BUILD)/main.o: kernel/kmain64.S $(BUILD)/user.bin $(BUILD)/exec.bin
	@mkdir -p $(BUILD)
	$(CC64) $(CFLAGS64) -c $< -o $@

$(BUILD)/meowos64.elf: $(BUILD)/boot32.o $(BUILD)/entry64.o $(BUILD)/main.o linker.ld
	$(LD) $(LDFLAGS64) -o $@ $(BUILD)/boot32.o $(BUILD)/entry64.o $(BUILD)/main.o
	@echo "built $@"
	@size $@

$(BUILD)/meowos64.bin: $(BUILD)/meowos64.elf
	objcopy -O binary $< $@
	@test $$(stat -c%s $@) -le 131072 || { echo "kernel too large for M0 stage2"; exit 1; }

$(BUILD)/mbr.o: ../boot/mbr.S
	@mkdir -p $(BUILD)
	$(CC32) -c $< -o $@
$(BUILD)/mbr.elf: $(BUILD)/mbr.o
	$(LD) -m elf_i386 -Ttext 0x7C00 -e _start -o $@ $<
$(BUILD)/mbr.bin: $(BUILD)/mbr.elf
	objcopy -O binary $< $@
	@test $$(stat -c%s $@) -eq 512

$(BUILD)/stage2.o: ../boot/stage2.S
	@mkdir -p $(BUILD)
	$(CC32) -DKERNEL_ENTRY=0 -c $< -o $@
$(BUILD)/stage2.elf: $(BUILD)/stage2.o
	$(LD) -m elf_i386 -Ttext 0x8000 -e _start2 -o $@ $<
$(BUILD)/stage2.bin: $(BUILD)/stage2.elf
	objcopy -O binary $< $@
	@test $$(stat -c%s $@) -le 8192

$(BUILD)/meowos64.img: $(BUILD)/mbr.bin $(BUILD)/stage2.bin $(BUILD)/meowos64.bin
	cp $(BUILD)/mbr.bin $@
	dd if=$(BUILD)/stage2.bin of=$@ bs=512 seek=1 conv=notrunc status=none
	dd if=$(BUILD)/meowos64.bin of=$@ bs=512 seek=17 conv=notrunc status=none
	truncate -s 139776 $@
	@echo "built $@"

img: $(BUILD)/meowos64.img

clean:
	rm -rf $(BUILD)
