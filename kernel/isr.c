#include "isr.h"
#include "console.h"
#include "keyboard.h"
#include "pic.h"
#include "timer.h"
#include "audio.h"
#include "types.h"

static const char *exception_names[32] = {
    "除零", "调试", "NMI", "断点", "溢出", "边界", "非法指令", "设备不可用",
    "双重错误", "协处理器段", "非法 TSS", "段不存在", "栈错误", "通用保护",
    "页错误", "保留", "x87 浮点", "对齐检查", "机器检查", "SIMD 浮点",
    "虚拟化", "控制保护", "保留", "保留", "保留", "保留", "保留", "保留",
    "虚拟化注入", "安全", "保留", "保留"
};

void isr_handler(registers_t *regs) {
    if (regs->int_no < 32) {
        console_set_color(COLOR_RED);
        console_printf("\n[喵呜] CPU 异常 %u: %s\n",
                       regs->int_no,
                       exception_names[regs->int_no]);
        console_printf("  eip=%x cs=%x eflags=%x err=%x\n",
                       regs->eip, regs->cs, regs->eflags, regs->err_code);
        console_set_color(COLOR_GREEN);
        for (;;) {
            cli();
            hlt();
        }
    }

    if (regs->int_no == 32) {
        timer_handler();
        pic_send_eoi(0);
    } else if (regs->int_no == 33) {
        keyboard_handler();
        pic_send_eoi(1);
    } else if (regs->int_no == 37) {
        audio_irq_handler();
        pic_send_eoi(5);
    } else if (regs->int_no >= 40) {
        pic_send_eoi((u8)(regs->int_no - 40));
    } else if (regs->int_no >= 32) {
        pic_send_eoi((u8)(regs->int_no - 32));
    }
}
