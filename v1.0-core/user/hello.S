.code64
.section .text
.global _start
_start:
    lea path_hello(%rip), %rbx
    xorl %ecx, %ecx
    movl $3, %eax
    int $0x80
    movl %eax, %ebx
    lea msg1(%rip), %rcx
    movl $8, %edx
    movl $1, %eax
    int $0x80

    xorl %ecx, %ecx
    xorl %edx, %edx
    movl $9, %eax
    int $0x80

    movl $4, %eax
    lea buf(%rip), %rcx
    movl $8, %edx
    int $0x80
    movl %eax, %edx
    movl $1, %eax
    movl $1, %ebx
    lea buf(%rip), %rcx
    int $0x80

    lea path_dir(%rip), %rbx
    movl $6, %eax
    int $0x80
    lea path_file(%rip), %rbx
    movl $1, %ecx
    movl $3, %eax
    int $0x80
    movl %eax, %ebx
    lea msg2(%rip), %rcx
    movl $7, %edx
    movl $1, %eax
    int $0x80

    xorl %ecx, %ecx
    xorl %edx, %edx
    movl $9, %eax
    int $0x80
    movl $4, %eax
    lea buf(%rip), %rcx
    movl $7, %edx
    int $0x80
    movl %eax, %edx
    movl $1, %eax
    movl $1, %ebx
    lea buf(%rip), %rcx
    int $0x80

    movl $3, %ebx
    xorl %ecx, %ecx
    lea buf2(%rip), %rdx
    movl $32, %esi
    movl $8, %eax
    int $0x80
    movl %eax, %edx
    movl $1, %eax
    movl $1, %ebx
    lea buf2(%rip), %rcx
    int $0x80

    movl $2, %eax
    int $0x80
1:  jmp 1b

.section .rodata
path_hello: .asciz "/hello.txt"
path_dir:   .asciz "/tmp/d"
path_file:  .asciz "/tmp/d/a.txt"
msg1:       .ascii "VFS2 OK\n"
msg2:       .ascii "DIR OK\n"

.section .bss
.align 16
buf:  .skip 64
buf2: .skip 64
