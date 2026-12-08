/* MeowOS v1.0 M1: pure assembly IDT/PIC/PIT/keyboard bring-up. */
.code64
.section .text, "ax"
.global kmain64
.extern serial_puts
.extern serial_putc

kmain64:
    cli
    cld
    call serial_init
    lea msg_m1(%rip), %rsi
    call serial_puts
    call setup_gdt

    /* bump physical page allocator smoke test */
    movq $0x300000, next_page(%rip)
    call pmm_alloc
    lea msg_pmm(%rip), %rsi
    call serial_puts
    call serial_hex
    movb $'\n', %al
    call serial_putc

    /* zero IDT (4096 bytes) */
    cld
    lea idt(%rip), %rdi
    xorl %eax, %eax
    movl $512, %ecx
    rep stosq

    /* build 48 IDT gates from isr_table */
    lea isr_table(%rip), %rsi
    lea idt(%rip), %rdi
    xorl %edx, %edx
1:
    movq (%rsi,%rdx,8), %rax
    movw %ax, 0(%rdi)
    movw $0x08, 2(%rdi)
    movb $0, 4(%rdi)
    movb $0x8E, 5(%rdi)
    shrq $16, %rax
    movw %ax, 6(%rdi)
    shrq $16, %rax
    movl %eax, 8(%rdi)
    movl $0, 12(%rdi)
    addq $16, %rdi
    incq %rdx
    cmpq $48, %rdx
    jb 1b

    /* int 0x80 gate: DPL=3, 64-bit interrupt gate */
    lea idt(%rip), %rdi
    addq $0x800, %rdi
    lea syscall_entry(%rip), %rax
    movw %ax, 0(%rdi)
    movw $0x08, 2(%rdi)
    movb $0, 4(%rdi)
    movb $0xEE, 5(%rdi)
    shrq $16, %rax
    movw %ax, 6(%rdi)
    shrq $16, %rax
    movl %eax, 8(%rdi)
    movl $0, 12(%rdi)

    lea idt(%rip), %rax
    lea idt_desc(%rip), %rdi
    movw $4095, 0(%rdi)
    movq %rax, 2(%rdi)
    lidt idt_desc(%rip)
    movq $0, ticks(%rip)

    /* PIC remap: IRQ0..15 -> 0x20..0x2F */
    movb $0x11, %al
    outb %al, $0x20
    outb %al, $0xA0
    movb $0x20, %al
    outb %al, $0x21
    movb $0x28, %al
    outb %al, $0xA1
    movb $0x04, %al
    outb %al, $0x21
    movb $0x02, %al
    outb %al, $0xA1
    movb $0x01, %al
    outb %al, $0x21
    outb %al, $0xA1
    movb $0xFC, %al          /* unmask IRQ0/IRQ1 */
    outb %al, $0x21
    movb $0xFF, %al
    outb %al, $0xA1

    /* PIT 100 Hz */
    movb $0x36, %al
    outb %al, $0x43
    movw $11932, %ax
    outb %al, $0x40
    movb %ah, %al
    outb %al, $0x40

    call fw_cfg_try
    testl %eax, %eax
    jnz fw_loaded
    call ata_init
    testl %eax, %eax
    jz ata_none
    xorl %edi, %edi
    lea ata_buf(%rip), %rsi
    call ata_read_sector
    testl %eax, %eax
    jz ata_none
    cmpl $0x31524142, ata_buf(%rip)
    jne ata_read_vfs
    lea msg_ata0(%rip), %rsi
    call serial_puts
    movl 12+ata_buf(%rip), %r9d
    testl %r9d, %r9d
    jz ata_none
    addl $511, %r9d
    shrl $9, %r9d
    lea ata_buf(%rip), %rsi
    lea bar_buf(%rip), %rdi
    movl $64, %ecx
    cld
    rep movsq
    movl $1, %r8d
ata_load_loop:
    cmpl %r9d, %r8d
    jae ata_bar_loaded
    movl %r8d, %edi
    lea ata_buf(%rip), %rsi
    call ata_read_sector
    testl %eax, %eax
    jz ata_none
    lea ata_buf(%rip), %rsi
    lea bar_buf(%rip), %rdi
    movl %r8d, %eax
    shll $9, %eax
    addq %rax, %rdi
    movl $64, %ecx
    cld
    rep movsq
    incl %r8d
    jmp ata_load_loop
ata_bar_loaded:
    lea msg_ata1(%rip), %rsi
    call serial_puts
    call bar_play
    jmp ata_done
fw_loaded:
    cmpl $0x31524142, bar_buf(%rip)
    jne ata_none
    call bar_play
    jmp ata_done
ata_read_vfs:
    movl $8, %edi
    lea ata_buf(%rip), %rsi
    call ata_read_sector
    testl %eax, %eax
    jz ata_none
    lea msg_ata(%rip), %rsi
    call serial_puts
    lea ata_buf(%rip), %rdi
    movl $4, %ecx
1:  movzbl (%rdi), %eax
    call serial_hex
    incq %rdi
    loop 1b
    movb $'\n', %al
    call serial_putc
    lea ata_buf(%rip), %rsi
    lea vfs_data+2048(%rip), %rdi
    movl $64, %ecx
    cld
    rep movsq
    lea vfs_sizes(%rip), %rdi
    movl $512, 16(%rdi)
    jmp ata_done
ata_none:
    lea msg_nodisk(%rip), %rsi
    call serial_puts
ata_done:
    /* copy user images: hello 0x180000, exec 0x1C0000 */
    lea user_code(%rip), %rsi
    movl $0x180000, %edi
    movl $user_len, %ecx
    cld
    rep movsb
    lea exec_code(%rip), %rsi
    movl $0x1C0000, %edi
    movl $exec_len, %ecx
    rep movsb

    lea msg_vga(%rip), %rsi
    call serial_puts
    call vga_palette
    call video_rle
    call sched_init
    sti
    /* iretq to ring3: SS, RSP, RFLAGS, CS, RIP */
    pushq $0x33
    pushq $0x1A0000
    pushq $0x202
    pushq $0x2B
    pushq $0x180000
    iretq
2:
    hlt
    jmp 2b

/* ---------------- GDT / TSS ---------------- */
setup_gdt:
    /* zero 104-byte TSS */
    cld
    lea tss(%rip), %rdi
    xorl %eax, %eax
    movl $13, %ecx
    rep stosq
    lea tss(%rip), %rdi
    movq $0x90000, 4(%rdi)      /* RSP0 */
    movw $0x68, 102(%rdi)       /* I/O map base */

    /* TSS descriptor at GDT entry 3 */
    lea gdt64(%rip), %rdi
    lea tss(%rip), %rax
    movw $0x67, 24(%rdi)
    movw %ax, 26(%rdi)
    shrq $16, %rax
    movb %al, 28(%rdi)
    movb $0x89, 29(%rdi)
    movb $0, 30(%rdi)
    shrq $8, %rax
    movb %al, 31(%rdi)
    shrq $8, %rax
    movl %eax, 32(%rdi)
    movl $0, 36(%rdi)

    lgdt gdt64_desc(%rip)
    movw $0x18, %ax
    ltr %ax
    ret

/* ---------------- physical page allocator ---------------- */
pmm_alloc:
    movq next_page(%rip), %rax
    addq $4096, next_page(%rip)
    ret

/* ---------------- ATA PIO read ---------------- */
ata_init:
    movw $0x3F6, %dx
    movb $2, %al
    outb %al, %dx
    movw $0x1F6, %dx
    movb $0xF0, %al
    outb %al, %dx
    movw $0x1F7, %dx
    inb %dx, %al
    cmpb $0, %al
    je 1f
    cmpb $0xFF, %al
    je 1f
    movl $1, %eax
    ret
1:  xorl %eax, %eax
    ret

ata_wait:
    movl $100000, %ecx
1:  movw $0x1F7, %dx
    inb %dx, %al
    testb $0x80, %al
    jz 2f
    loop 1b
    xorl %eax, %eax
    ret
2:  testb $0x08, %al
    jz 3f
    movl $1, %eax
    ret
3:  xorl %eax, %eax
    ret

ata_read_sector:
    movl %edi, %eax
    shrl $24, %eax
    orl $0xF0, %eax
    movw $0x1F6, %dx
    outb %al, %dx
    movw $0x1F2, %dx
    movb $1, %al
    outb %al, %dx
    movl %edi, %eax
    movw $0x1F3, %dx
    outb %al, %dx
    shrl $8, %eax
    movw $0x1F4, %dx
    outb %al, %dx
    shrl $8, %eax
    movw $0x1F5, %dx
    outb %al, %dx
    movw $0x1F7, %dx
    movb $0x20, %al
    outb %al, %dx
    call ata_wait
    testl %eax, %eax
    jz 1f
    movl $256, %ecx
    movq %rsi, %rdi
    cld
    movw $0x1F0, %dx
    rep insw
    movl $1, %eax
    ret
1:  xorl %eax, %eax
    ret

ata_write_sector:
    movl %edi, %eax
    shrl $24, %eax
    orl $0xF0, %eax
    movw $0x1F6, %dx
    outb %al, %dx
    movw $0x1F2, %dx
    movb $1, %al
    outb %al, %dx
    movl %edi, %eax
    movw $0x1F3, %dx
    outb %al, %dx
    shrl $8, %eax
    movw $0x1F4, %dx
    outb %al, %dx
    shrl $8, %eax
    movw $0x1F5, %dx
    outb %al, %dx
    movw $0x1F7, %dx
    movb $0x30, %al
    outb %al, %dx
    call ata_wait
    testl %eax, %eax
    jz 1f
    movl $256, %ecx
    movw $0x1F0, %dx
    cld
    rep outsw
    movw $0x1F7, %dx
    movb $0xE7, %al
    outb %al, %dx
    movl $1, %eax
    ret
1:  xorl %eax, %eax
    ret

/* ---------------- M8b VGA mode13 RLE ---------------- */
vga_palette:
    xorl %ecx, %ecx
1:  movw $0x3C8, %dx
    movb %cl, %al
    outb %al, %dx
    movl %ecx, %eax
    shrl $5, %eax
    imull $63, %eax
    xorl %edx, %edx
    movl $7, %ebx
    divl %ebx
    movw $0x3C9, %dx
    outb %al, %dx
    movl %ecx, %eax
    shrl $2, %eax
    andl $7, %eax
    imull $63, %eax
    xorl %edx, %edx
    movl $7, %ebx
    divl %ebx
    movw $0x3C9, %dx
    outb %al, %dx
    movl %ecx, %eax
    andl $3, %eax
    imull $63, %eax
    xorl %edx, %edx
    movl $3, %ebx
    divl %ebx
    movw $0x3C9, %dx
    outb %al, %dx
    incl %ecx
    cmpl $256, %ecx
    jb 1b
    ret

video_rle:
    lea vga_rle(%rip), %rsi
    movl $0xA0000, %edi
1:  lodsw
    testw %ax, %ax
    jz 2f
    movw %ax, %cx
    lodsw
    cld
    rep stosb
    jmp 1b
2:  ret

/* ---------------- fw_cfg BAR loader ---------------- */
fw_cfg_try:
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    movw $0x510, %dx
    movw $0x19, %ax
    outw %ax, %dx
    movw $0x511, %dx
    xorl %ebx, %ebx
    movl $4, %ecx
1:  inb %dx, %al
    movzbl %al, %eax
    shll $8, %ebx
    orl %eax, %ebx
    loop 1b
    /* ebx = entry count */
    testl %ebx, %ebx
    jz 9f
2:  movw $0x511, %dx
    lea fw_entry(%rip), %rdi
    movl $64, %ecx
3:  inb %dx, %al
    stosb
    loop 3b
    lea fw_entry+8(%rip), %rsi
    lea fw_name(%rip), %rdi
    movl $12, %ecx
    repe cmpsb
    jne 4f
    movzwl fw_entry+4(%rip), %eax
    rolw $8, %ax
    movl fw_entry(%rip), %ecx
    bswap %ecx
    testl %ecx, %ecx
    jz 9f
    cmpl $524288, %ecx
    ja 9f
    movw $0x510, %dx
    outw %ax, %dx
    movw $0x511, %dx
    lea bar_buf(%rip), %rdi
5:  inb %dx, %al
    stosb
    loop 5b
    movl $1, %eax
    jmp 8f
4:  decl %ebx
    jnz 2b
9:  xorl %eax, %eax
8:  popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    ret

/* ---------------- 1bpp byte -> 8 palette bytes ---------------- */
init_expand8:
    lea expand8(%rip), %rdi
    xorl %ecx, %ecx
1:  movl %ecx, %eax
    movl $8, %edx
2:  shlb $1, %al
    movb $0, (%rdi)
    jnc 3f
    movb $15, (%rdi)
3:  incq %rdi
    decl %edx
    jnz 2b
    incl %ecx
    cmpl $256, %ecx
    jb 1b
    ret

/* ---------------- BAR1 dirty-tile player ---------------- */
bar_play:
    call init_expand8
    call calibrate_tsc
    /* clear VGA before dirty-all first frame */
    movl $0xA0000, %edi
    xorl %eax, %eax
    movl $64000, %ecx
    cld
    rep stosb
    /* palette: 0 black, 15 white */
    movw $0x3C8, %dx
    xorl %eax, %eax
    outb %al, %dx
    movw $0x3C9, %dx
    xorl %eax, %eax
    outb %al, %dx
    outb %al, %dx
    outb %al, %dx
    movw $0x3C8, %dx
    movb $15, %al
    outb %al, %dx
    movw $0x3C9, %dx
    movb $63, %al
    outb %al, %dx
    outb %al, %dx
    outb %al, %dx

    lea bar_buf(%rip), %r12
    movzwl 10(%r12), %r14d      /* frames */
    addq $16, %r12              /* frame pointer */
    lea msg_bar(%rip), %rsi
    call serial_puts
    lea expand8(%rip), %rsi

bar_frame:
    testl %r14d, %r14d
    jz bar_done
    rdtsc
    shlq $32, %rdx
    orq %rdx, %rax
    addq tsc_frame(%rip), %rax
    movq %rax, frame_deadline(%rip)
    movzwl 0(%r12), %r13d       /* repeat */
    movzbl 2(%r12), %r9d        /* mode */
    addq $4, %r12
    testl %r9d, %r9d
    jz bar_full

    /* dirty: 30-byte bitset at r12, tile data after */
    lea 30(%r12), %r15
    xorl %r8d, %r8d
bar_tile_loop:
    cmpl $240, %r8d
    jae bar_tile_end
    movl %r8d, %eax
    movl %eax, %ecx
    shrl $3, %eax
    andl $7, %ecx
    /* frame bitset is at r12 */
    movzbl (%r12,%rax), %edx
    movl $7, %eax
    subl %ecx, %eax
    movl %eax, %ecx
    shrl %cl, %edx
    testb $1, %dl
    jz bar_tile_next

    /* tile x = idx % 20, y = idx / 20 */
    movl %r8d, %eax
    xorl %edx, %edx
    movl $20, %ecx
    divl %ecx
    movl %eax, %r10d            /* y */
    movl %edx, %r11d            /* x */
    imull $16, %r10d
    addl $4, %r10d
    imull $320, %r10d
    imull $16, %r11d
    addl %r11d, %r10d
    lea 0xA0000(%r10), %rdi

    movl $16, %r9d
bar_tile_row:
    movzwl 0(%r15), %eax
    rolw $8, %ax               /* 1bpp rows are big-endian */
    movl %eax, %edx
    shrl $8, %edx              /* left 8 pixels */
    movzbl %al, %ecx           /* right 8 pixels */
    movq (%rsi,%rdx,8), %rax
    movq %rax, 0(%rdi)
    movq (%rsi,%rcx,8), %rax
    movq %rax, 8(%rdi)
    addq $320, %rdi
    addq $2, %r15
    decl %r9d
    jnz bar_tile_row
bar_tile_next:
    incl %r8d
    jmp bar_tile_loop
bar_tile_end:
    movq %r15, %r12
    jmp bar_frame_done

bar_full:
    /* clear VGA */
    movl $0xA0000, %edi
    xorl %eax, %eax
    movl $64000, %ecx
    cld
    rep stosb
    /* source r12, 40 bytes/row, 192 rows, dest y=4 */
    movl $0xA0500, %edi
    movl $192, %r9d
bar_full_row:
    movl $40, %ecx
bar_full_byte:
    movzbl (%r12), %eax
    incq %r12
    movl $8, %edx
bar_full_bit:
    testb $0x80, %al
    jz 3f
    movb $15, (%rdi)
    jmp 4f
3:  movb $0, (%rdi)
4:  incq %rdi
    shlb $1, %al
    decl %edx
    jnz bar_full_bit
    decl %ecx
    jnz bar_full_byte
    decl %r9d
    jnz bar_full_row
    jmp bar_frame_done

bar_frame_done:
    /* Wait until this frame's absolute 1/12 s deadline. */
    call tsc_wait_deadline
    movl %r13d, %r10d
    testl %r10d, %r10d
    jz 2f
    decl %r10d
    jz 2f
1:  movq tsc_frame(%rip), %rax
    addq %rax, frame_deadline(%rip)
    call tsc_wait_deadline
    decl %r10d
    jnz 1b
2:  decl %r14d
    jmp bar_frame

bar_done:
    lea msg_bar_done(%rip), %rsi
    call serial_puts
1:  cli
    hlt
    jmp 1b

/* Calibrate TSC against six PIT-timed 1/12 s frames.  Playback then uses
 * absolute TSC deadlines, so dirty decode time is part of the frame budget. */
calibrate_tsc:
    pushq %rbx
    rdtsc
    shlq $32, %rdx
    orq %rdx, %rax
    movq %rax, %rbx
    movl $6, %r10d
1:  call pit_start_frame
    call pit_finish_frame
    decl %r10d
    jnz 1b
    rdtsc
    shlq $32, %rdx
    orq %rdx, %rax
    subq %rbx, %rax
    xorl %edx, %edx
    movl $6, %ecx
    divq %rcx
    movq %rax, tsc_frame(%rip)
    popq %rbx
    ret

tsc_wait_deadline:
1:  rdtsc
    shlq $32, %rdx
    orq %rdx, %rax
    cmpq frame_deadline(%rip), %rax
    jb 1b
    ret

/* PIT channel 2 reference used once for TSC calibration.
 * 1/12 s = 99432 PIT ticks, split into two 16-bit one-shots. */
pit_start_frame:
    inb $0x61, %al
    andb $0xFE, %al          /* gate off */
    outb %al, $0x61

    movb $0xB0, %al          /* channel 2, lo/hi, mode 0, binary */
    outb %al, $0x43
    movw $65535, %ax         /* 54.9 ms */
    movw $0x42, %dx
    outb %al, %dx
    movb %ah, %al
    outb %al, %dx

    inb $0x61, %al
    orb $0x01, %al           /* gate on */
    andb $0xFD, %al          /* speaker data off */
    outb %al, $0x61
    ret

pit_finish_frame:
    call pit_wait_out

    inb $0x61, %al
    andb $0xFE, %al          /* gate off */
    outb %al, $0x61

    movb $0xB0, %al
    outb %al, $0x43
    movw $33897, %ax         /* remaining 28.4 ms */
    movw $0x42, %dx
    outb %al, %dx
    movb %ah, %al
    outb %al, %dx

    inb $0x61, %al
    orb $0x01, %al
    andb $0xFD, %al
    outb %al, $0x61
    call pit_wait_out
    ret

pit_wait_out:
    inb $0x61, %al
    testb $0x20, %al         /* timer 2 OUT */
    jz pit_wait_out
    ret

/* ---------------- serial ---------------- */
serial_init:
    movw $0x3F9, %dx
    xorl %eax, %eax
    outb %al, %dx
    movw $0x3FB, %dx
    movb $0x80, %al
    outb %al, %dx
    movw $0x3F8, %dx
    movb $1, %al
    outb %al, %dx
    movw $0x3F9, %dx
    xorl %eax, %eax
    outb %al, %dx
    movw $0x3FB, %dx
    movb $3, %al
    outb %al, %dx
    movw $0x3FA, %dx
    movb $1, %al
    outb %al, %dx
    movw $0x3FC, %dx
    movb $0x0B, %al
    outb %al, %dx
    ret

serial_putc:
    pushq %rax
    pushq %rdx
    movw $0x3FD, %dx
1:  inb %dx, %al
    testb $0x20, %al
    jz 1b
    popq %rdx
    popq %rax
    movw $0x3F8, %dx
    outb %al, %dx
    ret

serial_puts:
    lodsb
    testb %al, %al
    jz 2f
    call serial_putc
    jmp serial_puts
2:  ret

serial_hex:
    pushq %rbx
    pushq %rcx
    movl %eax, %ebx
    movl $8, %ecx
1:  movl %ebx, %eax
    shrl $28, %eax
    cmpl $10, %eax
    jb 2f
    addl $('A'-10), %eax
    jmp 3f
2:  addl $'0', %eax
3:  call serial_putc
    shll $4, %ebx
    loop 1b
    popq %rcx
    popq %rbx
    ret

/* ---------------- exceptions ---------------- */
.macro EXC n
.global isr\n
isr\n:
    pushq $0
    pushq $\n
    jmp isr_common
.endm
EXC 0
EXC 1
EXC 2
EXC 3
EXC 4
EXC 5
EXC 6
EXC 7
EXC 8
EXC 9
EXC 10
EXC 11
EXC 12
EXC 13
EXC 14
EXC 15
EXC 16
EXC 17
EXC 18
EXC 19
EXC 20
EXC 21
EXC 22
EXC 23
EXC 24
EXC 25
EXC 26
EXC 27
EXC 28
EXC 29
EXC 30
EXC 31

/* IRQ stubs 32..47 */
.macro IRQ n
.global isr\n
isr\n:
    pushq $0
    pushq $\n
    jmp irq_common
.endm
.global isr32
isr32:
    jmp irq_timer
IRQ 33
IRQ 34
IRQ 35
IRQ 36
IRQ 37
IRQ 38
IRQ 39
IRQ 40
IRQ 41
IRQ 42
IRQ 43
IRQ 44
IRQ 45
IRQ 46
IRQ 47

syscall_entry:
    movq %rsp, syscall_frame(%rip)
    cmpl $1, %eax
    je sys_write
    cmpl $2, %eax
    je sys_exit
    cmpl $3, %eax
    je sys_open
    cmpl $4, %eax
    je sys_read
    cmpl $5, %eax
    je sys_close
    cmpl $6, %eax
    je sys_mkdir
    cmpl $8, %eax
    je sys_readdir
    cmpl $9, %eax
    je sys_seek
    cmpl $10, %eax
    je sys_fork
    cmpl $11, %eax
    je sys_exec
    cmpl $12, %eax
    je sys_wait
    cmpl $13, %eax
    je sys_getpid
    movq $-1, %rax
    iretq

/* rdi=path -> eax=index or -1 */
vfs_find:
    xorl %eax, %eax
1:  cmpl $8, %eax
    jae 9f
    movl %eax, %r10d
    shll $5, %r10d
    lea vfs_names(%rip), %rsi
    addq %r10, %rsi
    movq %rdi, %r11
2:  movb (%rsi), %cl
    cmpb (%r11), %cl
    jne 3f
    testb %cl, %cl
    jz 4f
    incq %rsi
    incq %r11
    jmp 2b
3:  incl %eax
    jmp 1b
4:  ret
9:  movl $-1, %eax
    ret

/* rdi=path, esi=type -> eax=index or -1 */
vfs_create:
    xorl %eax, %eax
    lea vfs_types(%rip), %r10
1:  cmpl $8, %eax
    jae 9f
    cmpb $0, (%r10,%rax,1)
    je 2f
    incl %eax
    jmp 1b
2:  movl %eax, %r11d
    shll $5, %r11d
    lea vfs_names(%rip), %r10
    addq %r11, %r10
    movq %rdi, %r11
3:  movb (%r11), %cl
    movb %cl, (%r10)
    testb %cl, %cl
    jz 4f
    incq %r10
    incq %r11
    jmp 3b
4:  lea vfs_types(%rip), %r10
    movb %sil, (%r10,%rax,1)
    lea vfs_sizes(%rip), %r10
    movl $0, (%r10,%rax,4)
    lea vfs_off(%rip), %r10
    movl $0, (%r10,%rax,4)
    ret
9:  movl $-1, %eax
    ret

sys_open:
    pushq %rcx
    movl %ebx, %edi
    call vfs_find
    popq %rcx
    cmpl $-1, %eax
    jne 1f
    testl $1, %ecx
    jz 2f
    movl %ebx, %edi
    movl $2, %esi
    call vfs_create
1:  cmpl $-1, %eax
    je 2f
    movl %eax, %r10d
    lea vfs_off(%rip), %r11
    movl $0, (%r11,%r10,4)
    addl $3, %eax
    iretq
2:  movq $-1, %rax
    iretq

sys_write:
    cmpl $1, %ebx
    je 3f
    cmpl $3, %ebx
    jb 4f
    cmpl $11, %ebx
    jae 4f
    movl %ebx, %eax
    subl $3, %eax
    lea vfs_types(%rip), %r10
    cmpb $2, (%r10,%rax,1)
    jne 4f
    movl %eax, %r10d
    shll $9, %eax
    lea vfs_data(%rip), %rdi
    addq %rax, %rdi
    movl %edx, %r8d
    movl %edx, %r9d
    movl %ecx, %esi
    movl %edx, %ecx
    cld
    rep movsb
    movl %r10d, %eax
    lea vfs_sizes(%rip), %r11
    movl %r9d, (%r11,%rax,4)
    movl $8, %edi
    lea vfs_data+2048(%rip), %rsi
    call ata_write_sector
    movl %r9d, %eax
    iretq
3:  movl %edx, %r8d
    movl %edx, %r9d
    movl %ecx, %esi
1:  testl %r8d, %r8d
    jz 2f
    movzbl (%rsi), %eax
    call serial_putc
    incq %rsi
    decl %r8d
    jmp 1b
2:  movl %r9d, %eax
    iretq
4:  movq $-1, %rax
    iretq

sys_read:
    cmpl $3, %ebx
    jb 3f
    cmpl $11, %ebx
    jae 3f
    movl %ebx, %eax
    subl $3, %eax
    movl %eax, %r10d
    lea vfs_types(%rip), %r11
    cmpb $2, (%r11,%rax,1)
    jne 3f
    lea vfs_sizes(%rip), %r11
    movl (%r11,%rax,4), %r8d
    lea vfs_off(%rip), %r11
    movl (%r11,%rax,4), %r9d
    subl %r9d, %r8d
    jbe 3f
    cmpl %edx, %r8d
    jbe 1f
    movl %edx, %r8d
1:  lea vfs_data(%rip), %rsi
    movl %r10d, %eax
    shll $9, %eax
    addq %rax, %rsi
    addq %r9, %rsi
    movl %ecx, %edi
    movl %r8d, %ecx
    cld
    rep movsb
    lea vfs_off(%rip), %r11
    addl %r8d, (%r11,%r10,4)
    movl %r8d, %eax
    iretq
3:  movq $-1, %rax
    iretq

sys_seek:
    cmpl $3, %ebx
    jb 1f
    cmpl $11, %ebx
    jae 1f
    movl %ebx, %eax
    subl $3, %eax
    lea vfs_off(%rip), %r10
    movl %ecx, (%r10,%rax,4)
    xorl %eax, %eax
    iretq
1:  movq $-1, %rax
    iretq

sys_mkdir:
    movl %ebx, %edi
    call vfs_find
    cmpl $-1, %eax
    jne 1f
    movl %ebx, %edi
    movl $1, %esi
    call vfs_create
    cmpl $-1, %eax
    je 2f
1:  xorl %eax, %eax
    iretq
2:  movq $-1, %rax
    iretq

sys_readdir:
    cmpl $3, %ebx
    jne 3f
    cmpl $4, %ecx
    jae 3f
    lea root_names(%rip), %rax
    movq (%rax,%rcx,8), %rsi
    movl %esi, %r9d
    movl %edx, %edi
    movl %esi, %r8d
    xorl %r9d, %r9d
1:  movb (%rsi), %al
    testb %al, %al
    jz 2f
    cmpl %r8d, %r9d
    jae 2f
    movb %al, (%rdi)
    incq %rsi
    incq %rdi
    incl %r9d
    jmp 1b
2:  movl %r9d, %eax
    iretq
3:  movq $-1, %rax
    iretq

sys_close:
    xorl %eax, %eax
    iretq

sys_exit:
    cli
    hlt
    jmp sys_exit

sys_fork:
    movq syscall_frame(%rip), %rsi
    lea procs(%rip), %rbx
    movl $0, %ecx
1:  cmpl $4, %ecx
    jae 9f
    movl %ecx, %eax
    imull $P_SIZE, %eax
    leaq (%rbx,%rax), %r10
    cmpq $0, P_USED(%r10)
    je 2f
    incl %ecx
    jmp 1b
2:  movq $1, P_USED(%r10)
    movq next_pid(%rip), %rax
    movq %rax, P_PID(%r10)
    incq next_pid(%rip)
    movq 0(%rsi), %rax
    movq %rax, P_RIP(%r10)
    movq 8(%rsi), %rax
    movq %rax, P_CS(%r10)
    movq 16(%rsi), %rax
    movq %rax, P_RFLAGS(%r10)
    movq 24(%rsi), %rax
    subq $0x10000, %rax
    movq %rax, P_RSP(%r10)
    movq 32(%rsi), %rax
    movq %rax, P_SS(%r10)
    movq $0, P_RAX(%r10)
    movq P_PID(%r10), %rax
    iretq
9:  movq $-1, %rax
    iretq

sys_exec:
    movq syscall_frame(%rip), %rsi
    movl cur_proc(%rip), %eax
    imull $P_SIZE, %eax
    lea procs(%rip), %rbx
    addq %rax, %rbx
    movq $0x1C0000, P_RIP(%rbx)
    movq $0x1D0000, P_RSP(%rbx)
    movq $0x2B, P_CS(%rbx)
    movq $0x33, P_SS(%rbx)
    movq $0x202, P_RFLAGS(%rbx)
    movq P_RIP(%rbx), %rax
    movq %rax, 0(%rsi)
    movq P_RSP(%rbx), %rax
    movq %rax, 24(%rsi)
    movq P_CS(%rbx), %rax
    movq %rax, 8(%rsi)
    movq P_SS(%rbx), %rax
    movq %rax, 32(%rsi)
    xorl %eax, %eax
    iretq

sys_wait:
    xorl %eax, %eax
    iretq

sys_getpid:

sys_getpid:
    movl cur_proc(%rip), %eax
    imull $P_SIZE, %eax
    lea procs(%rip), %r10
    movq P_PID(%r10,%rax), %rax
    iretq

/* Preemptive round-robin timer: save current frame/regs, restore next. */
irq_timer:
    movq %rsp, timer_frame(%rip)
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movl cur_proc(%rip), %eax
    imull $P_SIZE, %eax
    lea procs(%rip), %rbx
    addq %rax, %rbx
    movq 56(%rsp), %rax      /* R15 */
    movq %rax, P_R15(%rbx)
    movq 64(%rsp), %rax
    movq %rax, P_R14(%rbx)
    movq 72(%rsp), %rax
    movq %rax, P_R13(%rbx)
    movq 80(%rsp), %rax
    movq %rax, P_R12(%rbx)
    movq 88(%rsp), %rax
    movq %rax, P_R11(%rbx)
    movq 96(%rsp), %rax
    movq %rax, P_R10(%rbx)
    movq 104(%rsp), %rax
    movq %rax, P_R9(%rbx)
    movq 112(%rsp), %rax
    movq %rax, P_R8(%rbx)
    movq 120(%rsp), %rax
    movq %rax, P_RBP(%rbx)
    movq 128(%rsp), %rax
    movq %rax, P_RDI(%rbx)
    movq 136(%rsp), %rax
    movq %rax, P_RSI(%rbx)
    movq 144(%rsp), %rax
    movq %rax, P_RDX(%rbx)
    movq 152(%rsp), %rax
    movq %rax, P_RCX(%rbx)
    movq 160(%rsp), %rax
    movq %rax, P_RBX(%rbx)
    movq 168(%rsp), %rax
    movq %rax, P_RAX(%rbx)

    movq timer_frame(%rip), %rsi
    movq 0(%rsi), %rax
    movq %rax, P_RIP(%rbx)
    movq 8(%rsi), %rax
    movq %rax, P_CS(%rbx)
    movq 16(%rsi), %rax
    movq %rax, P_RFLAGS(%rbx)
    movq 24(%rsi), %rax
    movq %rax, P_RSP(%rbx)
    movq 32(%rsi), %rax
    movq %rax, P_SS(%rbx)

    movb $0x20, %al
    outb %al, $0x20

    /* next used process */
    movl cur_proc(%rip), %r12d
    movl $4, %ecx
1:  incl %r12d
    andl $3, %r12d
    movl %r12d, %eax
    imull $P_SIZE, %eax
    lea procs(%rip), %rbx
    addq %rax, %rbx
    cmpq $1, P_USED(%rbx)
    je 2f
    loop 1b

2:  movl %r12d, cur_proc(%rip)
    movq timer_frame(%rip), %rsi
    movq P_RIP(%rbx), %rax
    movq %rax, 0(%rsi)
    movq P_CS(%rbx), %rax
    movq %rax, 8(%rsi)
    movq P_RFLAGS(%rbx), %rax
    movq %rax, 16(%rsi)
    movq P_RSP(%rbx), %rax
    movq %rax, 24(%rsi)
    movq P_SS(%rbx), %rax
    movq %rax, 32(%rsi)

    movq P_RAX(%rbx), %rax
    movq P_RCX(%rbx), %rcx
    movq P_RDX(%rbx), %rdx
    movq P_RSI(%rbx), %rsi
    movq P_RDI(%rbx), %rdi
    movq P_RBP(%rbx), %rbp
    movq P_R8(%rbx), %r8
    movq P_R9(%rbx), %r9
    movq P_R10(%rbx), %r10
    movq P_R11(%rbx), %r11
    movq P_R12(%rbx), %r12
    movq P_R13(%rbx), %r13
    movq P_R14(%rbx), %r14
    movq P_R15(%rbx), %r15
    movq timer_frame(%rip), %rsp
    iretq

sched_init:
    lea procs(%rip), %rdi
    xorl %eax, %eax
    movl $88, %ecx
    cld
    rep stosq
    /* process 0 */
    lea procs(%rip), %rbx
    movq $1, P_USED(%rbx)
    movq $1, P_PID(%rbx)
    movq $0x180000, P_RIP(%rbx)
    movq $0x2B, P_CS(%rbx)
    movq $0x202, P_RFLAGS(%rbx)
    movq $0x1A0000, P_RSP(%rbx)
    movq $0x33, P_SS(%rbx)
    movl $0, cur_proc(%rip)
    movq $2, next_pid(%rip)
    ret

isr_common:
    movq (%rsp), %rax
    lea msg_exc(%rip), %rsi
    call serial_puts
    call serial_hex
    movb $'\n', %al
    call serial_putc
1:  cli
    hlt
    jmp 1b

irq_common:
    movq (%rsp), %rax
    cmpq $32, %rax
    je irq0
    cmpq $33, %rax
    je irq1
    jmp irq_eoi

irq0:
    incq ticks(%rip)
    movq ticks(%rip), %rax
    xorl %edx, %edx
    movl $100, %ecx
    divq %rcx
    testq %rdx, %rdx
    jnz irq_eoi
    movb $'.', %al
    call serial_putc
    jmp irq_eoi

irq1:
    movw $0x60, %dx
    inb %dx, %al
    pushq %rax
    movb $'K', %al
    call serial_putc
    popq %rax
    call serial_hex
    jmp irq_eoi

irq_eoi:
    movb $0x20, %al
    outb %al, $0x20
    addq $16, %rsp
    iretq

.section .rodata
.align 8
user_code:
    .incbin "build/user.bin"
user_end:
.equ user_len, user_end - user_code
exec_code:
    .incbin "build/exec.bin"
exec_end:
.equ exec_len, exec_end - exec_code


msg_m1: .asciz "MeowOS v1.0 x86_64 M8c-b: JPEG SOF parse\n"
msg_vga: .asciz "VGA 320x200x8 RLE\n"
msg_bar: .asciz "BAR1 dirty player\n"
msg_ata0: .asciz "ATA BAR start\n"
msg_ata1: .asciz "ATA BAR loaded\n"
msg_bar_done: .asciz "BAR1 done\n"
fw_name: .asciz "opt/meow/bar"
vga_rle:
    .word 8000,4
    .word 8000,12
    .word 8000,9
    .word 8000,14
    .word 8000,1
    .word 8000,15
    .word 8000,8
    .word 8000,7
    .word 0,0
msg_ata: .asciz "ATA "
msg_nodisk: .asciz "NODEV\n"
msg_pmm: .asciz "PMM "
msg_exc: .asciz "EXC "

.section .data
.align 16
vfs_names:
    .asciz "/"
    .balign 32
    .asciz "/dev"
    .balign 32
    .asciz "/tmp"
    .balign 32
    .asciz "/home"
    .balign 32
    .asciz "/hello.txt"
    .balign 32
    .skip 32
    .skip 32
    .skip 32
vfs_types:  .byte 1,1,1,1,2,0,0,0
vfs_sizes:  .long 0,0,0,0,0,0,0,0
root_names: .quad rn_dev, rn_tmp, rn_home, rn_hello
rn_dev:     .asciz "dev"
rn_tmp:     .asciz "tmp"
rn_home:    .asciz "home"
rn_hello:   .asciz "hello.txt"

.align 16
gdt64:
    .quad 0
    .quad 0x00AF9A000000FFFF
    .quad 0x00CF92000000FFFF
    .quad 0
    .quad 0
    .quad 0x00AFFA000000FFFF
    .quad 0x00CFF2000000FFFF
gdt64_end:
gdt64_desc:
    .word gdt64_end - gdt64 - 1
    .quad gdt64

.align 8
isr_table:
    .quad isr0,isr1,isr2,isr3,isr4,isr5,isr6,isr7
    .quad isr8,isr9,isr10,isr11,isr12,isr13,isr14,isr15
    .quad isr16,isr17,isr18,isr19,isr20,isr21,isr22,isr23
    .quad isr24,isr25,isr26,isr27,isr28,isr29,isr30,isr31
    .quad isr32,isr33,isr34,isr35,isr36,isr37,isr38,isr39
    .quad isr40,isr41,isr42,isr43,isr44,isr45,isr46,isr47

.equ P_RAX,0
.equ P_RBX,8
.equ P_RCX,16
.equ P_RDX,24
.equ P_RSI,32
.equ P_RDI,40
.equ P_RBP,48
.equ P_R8,56
.equ P_R9,64
.equ P_R10,72
.equ P_R11,80
.equ P_R12,88
.equ P_R13,96
.equ P_R14,104
.equ P_R15,112
.equ P_RIP,120
.equ P_CS,128
.equ P_RFLAGS,136
.equ P_RSP,144
.equ P_SS,152
.equ P_PID,160
.equ P_USED,168
.equ P_SIZE,176

.section .bss
.align 16
procs: .skip 704
cur_proc: .skip 4
next_pid: .skip 8
timer_frame: .skip 8
syscall_frame: .skip 8
.align 8
tsc_frame: .skip 8
frame_deadline: .skip 8
.align 16
idt: .skip 4096
.align 16
tss: .skip 104
.align 8
ticks: .skip 8
next_page: .skip 8
vfs_off: .skip 32
vfs_data: .skip 4096
ata_buf: .skip 512
bar_buf: .skip 524288
.align 8
expand8: .skip 2048
fw_entry: .skip 64
idt_desc: .skip 10
