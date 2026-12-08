.code64
.section .text
.global _start
_start:
    lea msg(%rip), %rdi
    call lib_puts
    movq $0x1234ABCD, %rdi
    call lib_puthex
    lea nl(%rip), %rdi
    call lib_puts
1:  jmp 1b

.section .rodata
msg: .asciz "LIBC OK\n"
nl:  .asciz "\n"
