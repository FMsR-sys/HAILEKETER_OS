#include "pit.hpp"

namespace pit
{
    static volatile uint32_t g_ticks = 0;

    void init(uint32_t hz)
    {
        uint32_t div = 1193182u / hz;
        if (div > 65535u) div = 65535u;
        if (div < 1u)     div = 1u;

        io::write_uint8(0x43, 0x36);
        io::write_uint8(0x40, (uint8_t)(div & 0xFF));
        io::write_uint8(0x40, (uint8_t)((div >> 8) & 0xFF));
    }

    uint32_t ticks() { return g_ticks; }

    void on_irq()    // 由 isr 注册进来
    {
        g_ticks++;
    }
}