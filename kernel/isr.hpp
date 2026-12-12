#ifndef ISR_HPP
#define ISR_HPP

#include "io.hpp"

typedef void (*isr_handler_t)();
extern "C" void (*irq_stub_table[16])();

namespace isr
{
    void init();
    void add_handler(uint32_t irq , isr_handler_t fn);  //注册中断
}

#endif