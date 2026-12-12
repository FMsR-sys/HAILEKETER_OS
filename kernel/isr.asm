[bits 32]
extern isr_dispatch

; ---- 16 个 IRQ 桩，统一 push 中断号（0..15）后进入公共路径 ----
%macro IRQ_STUB 1
global irq%1
irq%1:
    push %1
    jmp irq_common
%endmacro

IRQ_STUB 0
IRQ_STUB 1
IRQ_STUB 2
IRQ_STUB 3
IRQ_STUB 4
IRQ_STUB 5
IRQ_STUB 6
IRQ_STUB 7
IRQ_STUB 8
IRQ_STUB 9
IRQ_STUB 10
IRQ_STUB 11
IRQ_STUB 12
IRQ_STUB 13
IRQ_STUB 14
IRQ_STUB 15

irq_common:
    pusha
    ; 进入 CPU 中断时，栈上依次是：eflags, cs, eip
    ; 然后我们的 push %1 压了一个 4 字节中断号
    ; pusha 又压了 8 个 4 字节 = 32
    ; 所以中断号在 [esp + 32]
    mov eax, [esp + 32]
    push eax
    call isr_dispatch
    add esp, 4          ; 丢掉参数
    popa
    add esp, 4          ; 丢掉中断号
    iret

; ---- 给 C++ 用的跳转表 ----
global irq_stub_table
irq_stub_table:
    dd irq0,  irq1,  irq2,  irq3
    dd irq4,  irq5,  irq6,  irq7
    dd irq8,  irq9,  irq10, irq11
    dd irq12, irq13, irq14, irq15