.code64
.section .text
.global lib_write, lib_putc, lib_puts, lib_strlen, lib_memcpy, lib_memset, lib_puthex

/* rdi=buf, rsi=len -> rax */
lib_write:
    pushq %rbx
    movl %edi, %ecx
    movl %esi, %edx
    movl $1, %ebx
    movl $1, %eax
    int $0x80
    popq %rbx
    ret

/* dil=char */
lib_putc:
    pushq %rdi
    lea cbuf(%rip), %rdi
    movb %sil, (%rdi)
    movl $1, %esi
    call lib_write
    popq %rdi
    ret

/* rdi=string */
lib_strlen:
    xorl %eax, %eax
1:  cmpb $0, (%rdi,%rax)
    je 2f
    incq %rax
    jmp 1b
2:  ret

/* rdi=string */
lib_puts:
    pushq %rdi
    call lib_strlen
    movl %eax, %esi
    popq %rdi
    call lib_write
    ret

/* rdi=dst, rsi=src, rdx=len */
lib_memcpy:
    movq %rdx, %rcx
    cld
    rep movsb
    ret

/* rdi=dst, sil=val, rdx=len */
lib_memset:
    movq %rdx, %rcx
    movb %sil, %al
    cld
    rep stosb
    ret

/* rdi=value, prints 16 hex digits */
lib_puthex:
    pushq %rbx
    movq %rdi, %rbx
    movl $16, %ecx
1:  movq %rbx, %rax
    shrq $60, %rax
    cmpl $10, %eax
    jb 2f
    addl $('A'-10), %eax
    jmp 3f
2:  addl $'0', %eax
3:  movb %al, %sil
    pushq %rcx
    call lib_putc
    popq %rcx
    shlq $4, %rbx
    loop 1b
    popq %rbx
    ret

.section .bss
cbuf: .skip 1
