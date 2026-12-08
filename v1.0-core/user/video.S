.code64
.section .text
.global _start
_start:
    lea title(%rip), %rdi
    call lib_puts
    lea data(%rip), %rsi
1:  movzbl (%rsi), %ecx
    testl %ecx, %ecx
    jz 2f
    incq %rsi
3:  pushq %rcx
    pushq %rsi
    movzbl (%rsi), %esi
    call lib_putc
    popq %rsi
    incq %rsi
    popq %rcx
    decl %ecx
    jnz 3b
    jmp 1b
2:  lea nl(%rip), %rdi
    call lib_puts
4:  jmp 4b

.section .rodata
title: .asciz "RLE VIDEO 16x8\n"
nl: .asciz "\n"
/* count,byte pairs: 16x8 = 128 cells */
data:
    .byte 16,'#',16,' ',16,'#',16,' ',16,'#',16,' ',16,'#',16,' '
    .byte 16,' ',16,'#',16,' ',16,'#',16,' ',16,'#',16,' ',16,'#'
    .byte 16,'#',16,'#',16,' ',16,' ',16,'#',16,'#',16,' ',16,' '
    .byte 16,' ',16,' ',16,'#',16,'#',16,' ',16,' ',16,'#',16,'#'
    .byte 16,'#',16,' ',16,'#',16,' ',16,'#',16,' ',16,'#',16,' '
    .byte 16,' ',16,'#',16,' ',16,'#',16,' ',16,'#',16,' ',16,'#'
    .byte 16,'#',16,' ',16,' ',16,'#',16,' ',16,' ',16,'#',16,'#'
    .byte 16,' ',16,'#',16,'#',16,' ',16,'#',16,'#',16,' ',16,' '
    .byte 0,0
