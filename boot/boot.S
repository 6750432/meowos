/* 喵OS 的启动小爪印喵。
 *
 * Multiboot 1 头 + 清 BSS + 设置栈 + 调用 C 内核。
 * 除了这里和 isr.S 的中断入口，其余都是纯 C 喵。
 */

.set MB_MAGIC, 0x1BADB002
.set MB_FLAGS, 0x00000003          /* 页对齐 + 需要内存信息 */
.set MB_CHECKSUM, -(MB_MAGIC + MB_FLAGS)

.section .multiboot, "a"
.align 4
.long MB_MAGIC
.long MB_FLAGS
.long MB_CHECKSUM

.section .bss
.align 16
stack_bottom:
    .skip 65536
stack_top:

.section .text
.global _start
.type _start, @function
_start:
    cli
    mov %eax, %esi                 /* multiboot magic；ebx 里是 mbi，rep stosb 不会动它喵 */

    /* 有些加载器不会帮我们清 .bss，猫自己舔干净喵 */
    mov $__bss_start, %edi
    mov $__bss_end, %ecx
    sub %edi, %ecx
    xor %eax, %eax
    rep stosb

    mov $stack_top, %esp
    xor %ebp, %ebp                 /* 栈回溯到此为止 */

    push %ebx                      /* multiboot_info_t * */
    push %esi                      /* magic */
    call kernel_main

.hang:
    cli
    hlt
    jmp .hang

/* void gdt_flush(struct gdt_ptr *ptr) */
.global gdt_flush
.type gdt_flush, @function
gdt_flush:
    mov 4(%esp), %eax
    lgdt (%eax)

    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss

    ljmp $0x08, $1f
1:
    ret

.global tss_flush
.type tss_flush, @function
tss_flush:
    mov $0x2B, %ax
    ltr %ax
    ret
