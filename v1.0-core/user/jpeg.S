.code64
.section .text
.global _start
_start:
    lea title(%rip), %rdi
    call lib_puts
    lea jpg(%rip), %rsi
    lea jpg_end(%rip), %r8
1:  cmpq %r8, %rsi
    jae 5f
    cmpb $0xFF, (%rsi)
    jne 2f
    cmpb $0xC0, 1(%rsi)
    je 3f
    cmpb $0xC2, 1(%rsi)
    je 3f
2:  incq %rsi
    jmp 1b
3:  movzbl 7(%rsi), %edi
    shll $8, %edi
    movzbl 8(%rsi), %eax
    orl %eax, %edi
    call lib_puthex
    movb $'x', %sil
    call lib_putc
    lea jpg(%rip), %rsi
    lea jpg_end(%rip), %r8
4:  cmpq %r8, %rsi
    jae 5f
    cmpb $0xFF, (%rsi)
    jne 6f
    cmpb $0xC0, 1(%rsi)
    je 7f
    cmpb $0xC2, 1(%rsi)
    je 7f
6:  incq %rsi
    jmp 4b
7:  movzbl 5(%rsi), %edi
    shll $8, %edi
    movzbl 6(%rsi), %eax
    orl %eax, %edi
    call lib_puthex
5:  lea nl(%rip), %rdi
    call lib_puts
8:  jmp 8b
.section .rodata
title: .asciz "JPEG SOF "
nl: .asciz "\n"
.section .data
.align 8
jpg:
    .incbin "user/test.jpg"
jpg_end:
