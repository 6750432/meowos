.code64
.section .text
.global _start
_start:
    lea title(%rip), %rdi
    call lib_puts
    lea bmp(%rip), %rsi
    movl 10(%rsi), %r8d
    movl 18(%rsi), %r9d
    movl 22(%rsi), %r10d
    leal (%r9,%r9,2), %r11d
    addl $3, %r11d
    andl $-4, %r11d
    xorl %r12d, %r12d          /* y */
1:  cmpl $200, %r12d
    jae 4f
    xorl %r13d, %r13d          /* x */
2:  cmpl $320, %r13d
    jae 3f
    movl %r13d, %eax
    xorl %edx, %edx
    movl $20, %ecx
    divl %ecx                  /* eax=sx */
    movl %eax, %r14d
    movl %r12d, %eax
    xorl %edx, %edx
    movl $13, %ecx
    divl %ecx                  /* eax=sy */
    movl %r10d, %ecx
    decl %ecx
    subl %eax, %ecx            /* src row */
    imull %r11d, %ecx
    leal (%rcx,%r8), %ecx
    leal (%rcx,%r14,2), %ecx
    addl %r14d, %ecx           /* + sx*3 */
    movzbl (%rsi,%rcx), %eax   /* B */
    movzbl 1(%rsi,%rcx), %edx  /* G */
    movzbl 2(%rsi,%rcx), %edi  /* R */
    shrl $6, %eax
    shrl $3, %edx
    andl $7, %edx
    shll $2, %edx
    andl $0xE0, %edi
    orl %edx, %eax
    orl %edi, %eax
    movl %r12d, %ecx
    imull $320, %ecx
    addl %r13d, %ecx
    movb %al, 0xA0000(%rcx)
    incl %r13d
    jmp 2b
3:  incl %r12d
    jmp 1b
4:  lea nl(%rip), %rdi
    call lib_puts
5:  jmp 5b
.section .rodata
title: .asciz "BMP DECODE 16x16\n"
nl: .asciz "\n"
.section .data
.align 8
bmp:
    .incbin "user/bmp16.bmp"
