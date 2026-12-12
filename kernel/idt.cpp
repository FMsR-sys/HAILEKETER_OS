#include "idt.hpp"

namespace idt
{
    static idt_entry table[256];
    static idt_ptr   pointer;

    // 兜底：任何没单独设置的中断都停在这里
    static void trap()
    {
        asm volatile("cli");
        while (true) asm volatile("hlt");
    }

    void set(uint32_t index, void (*handler)())
    {
        uint32_t addr = (uint32_t)handler;
        table[index].offset_low  = (uint16_t)(addr & 0xFFFF);
        table[index].selector    = 0x08;
        table[index].zero        = 0;
        table[index].flags       = 0x8E;
        table[index].offset_high = (uint16_t)((addr >> 16) & 0xFFFF);
    }

    void init()
    {
        for (uint32_t i = 0; i < 256; i++)
            set(i, trap);

        pointer.limit = (uint16_t)(sizeof(table) - 1);
        pointer.base  = (uint32_t)&table;
        asm volatile("lidt (%0)" : : "r"(&pointer));
    }
}