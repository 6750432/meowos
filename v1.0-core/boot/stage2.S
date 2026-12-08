/* MeowBoot stage 2: 把内核从 LBA 17 读到 0x10000，
 * 进保护模式，搬到 1 MiB，清 BSS，跳进 C 内核喵。
 */

.code16
.section .text
.global _start2
_start2:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0x7000, %sp
    cld
    sti

    call serial_init

    /* 内核：4 块 × 64 扇区 = 128 KiB，从 LBA 17 到 0x10000 */
    movw $17, lba_low
    movw $0, lba_high
    movw $0x1000, dest_seg
    movw $4, chunks

read_loop:
    movw $64, dap_count
    movw $0, dap_offset
    movw dest_seg, %ax
    movw %ax, dap_segment
    movw lba_low, %ax
    movw %ax, dap_lba
    movw lba_high, %ax
    movw %ax, dap_lba + 2
    movw $0, dap_lba + 4
    movw $0, dap_lba + 6

    movw $dap, %si
    movb 0x600, %dl
    movb $0x42, %ah
    int $0x13
    jc fail

    addw $0x800, dest_seg
    addw $64, lba_low
    adcw $0, lba_high
    decw chunks
    jnz read_loop

    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es

    /* 复制 BIOS 8x16 字体到 0x4000，供 VBE 视频后恢复文本喵 */
    movw $0x1130, %ax
    movb $0x06, %bh
    int $0x10
    pushw %es
    popw %ds
    movw %bp, %si
    xorw %ax, %ax
    movw %ax, %es
    movw $0x4000, %di
    movw $4096, %cx
    cld
    rep movsb
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es

    /* M8b: VGA mode 13h, 320x200x8 */
    movw $0x0013, %ax
    int $0x10
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es

    /* 开 A20 */
    inb $0x92, %al
    orb $0x02, %al
    andb $0xFE, %al
    outb %al, $0x92

    cli
    lgdt gdt_desc

    movl %cr0, %eax
    orl $1, %eax
    movl %eax, %cr0

    .byte 0x66, 0xEA
    .long pm_entry
    .word 0x08

/* ------------------------------------------------------------ 32 位 */

.code32
pm_entry:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl $0x90000, %esp

    /* 0x10000 -> 0x100000，128 KiB */
    cld
    movl $0x10000, %esi
    movl $0x100000, %edi
    movl $0x8000, %ecx
    rep movsl

    /* 清 BSS：0x120000 .. 0xC00000 */
    movl $0x120000, %edi
    movl $0x2B8000, %ecx
    xorl %eax, %eax
    rep stosl

    movl $0x2BADB002, %eax
    xorl %ebx, %ebx
    movl $KERNEL_ENTRY, %ecx
    addl $0x100000, %ecx
    jmp *%ecx

/* ------------------------------------------------------------ 16 位数据/工具 */

.code16
serial_init:
    movw $0x3F8 + 1, %dx
    xorb %al, %al
    outb %al, %dx
    movw $0x3F8 + 3, %dx
    movb $0x80, %al
    outb %al, %dx
    movw $0x3F8 + 0, %dx
    movb $1, %al
    outb %al, %dx
    movw $0x3F8 + 1, %dx
    xorb %al, %al
    outb %al, %dx
    movw $0x3F8 + 3, %dx
    movb $0x03, %al
    outb %al, %dx
    movw $0x3F8 + 2, %dx
    movb $0x01, %al
    outb %al, %dx
    movw $0x3F8 + 4, %dx
    movb $0x0B, %al
    outb %al, %dx
    ret

serial_putc:
    pushw %ax
    pushw %dx
    movw $0x3F8 + 5, %dx
1:
    inb %dx, %al
    testb $0x20, %al
    jz 1b
    popw %dx
    popw %ax
    movw $0x3F8, %dx
    outb %al, %dx
    ret

serial_puts:
    lodsb
    testb %al, %al
    jz 2f
    call serial_putc
    jmp serial_puts
2:
    ret

fail:
    movw $sfail, %si
    call serial_puts
.halt:
    cli
    hlt
    jmp .halt

.align 4
dap:
    .byte 0x10, 0
dap_count:
    .word 0
dap_offset:
    .word 0
dap_segment:
    .word 0
dap_lba:
    .quad 0

lba_low:
    .word 0
lba_high:
    .word 0
dest_seg:
    .word 0
chunks:
    .word 0

.align 8
gdt:
    .quad 0
    .quad 0x00CF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt_end:
gdt_desc:
    .word gdt_end - gdt - 1
    .long gdt

sfail:
    .asciz "stage2 disk read failed\r\n"
