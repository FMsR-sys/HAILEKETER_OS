#include "isr.hpp"
#include "idt.hpp"
#include "pic.hpp"

namespace isr
{
    static volatile isr_handler_t handlers[16] = {};

    void add_handler(uint32_t irq , isr_handler_t fn)
    {
        if (irq < 16) handlers[irq] = fn;
    }

    void init()
    {
        for (uint32_t i = 0; i < 16; i++)
        {
            idt::set(0x20 + i, irq_stub_table[i]);
        }
    }

    isr_handler_t get(uint32_t irq)
    {
        return irq < 16 ? handlers[irq] : nullptr;
    }
}

extern "C" void isr_dispatch(uint32_t irq)
{
    isr_handler_t fn = isr::get(irq);
    if (fn) fn();
    pic::eoi(irq);
}