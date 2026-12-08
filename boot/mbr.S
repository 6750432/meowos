/* MeowBoot stage 1: 一个 512 字节的 BIOS 引导扇区喵。
 * 只做三件事：初始化串口、用 INT 13h LBA 读 stage2、跳过去。
 */

.code16
.section .text
.global _start
_start:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0x7C00, %sp
    sti

    cld
    movb %dl, boot_drive
    movb %dl, 0x600
    call serial_init
    movw $msg_start, %si
    call serial_puts

    /* 重置磁盘 */
    movb boot_drive, %dl
    xorb %ah, %ah
    int $0x13
    jc fail

    /* 读 stage2：LBA 1，16 个扇区，到 0000:8000 */
    movw $16, dap_count
    movw $0x8000, dap_offset
    movw $0x0000, dap_segment
    movw $1, dap_lba
    movw $0, dap_lba + 2
    movw $0, dap_lba + 4
    movw $0, dap_lba + 6

    movw $dap, %si
    movb boot_drive, %dl
    movb $0x42, %ah
    int $0x13
    jc fail

    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movb boot_drive, %dl
    ljmp $0x0000, $0x8000

fail:
    movw $msg_fail, %si
    call serial_puts
.halt:
    cli
    hlt
    jmp .halt

/* ------------------------------------------------------------ 串口 */

.set COM1, 0x3F8

serial_init:
    movw $COM1 + 1, %dx
    xorb %al, %al
    outb %al, %dx
    movw $COM1 + 3, %dx
    movb $0x80, %al
    outb %al, %dx
    movw $COM1 + 0, %dx
    movb $1, %al
    outb %al, %dx
    movw $COM1 + 1, %dx
    xorb %al, %al
    outb %al, %dx
    movw $COM1 + 3, %dx
    movb $0x03, %al
    outb %al, %dx
    movw $COM1 + 2, %dx
    movb $0x01, %al
    outb %al, %dx
    movw $COM1 + 4, %dx
    movb $0x0B, %al
    outb %al, %dx
    ret

serial_putc:
    pushw %ax
    pushw %dx
    movw $COM1 + 5, %dx
1:
    inb %dx, %al
    testb $0x20, %al
    jz 1b
    popw %dx
    popw %ax
    movw $COM1, %dx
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

/* ------------------------------------------------------------ 数据 */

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

boot_drive:
    .byte 0

msg_start:
    .asciz "MeowBoot 0.8\r\n"
msg_fail:
    .asciz "disk read failed\r\n"

.org 510
.word 0xAA55
