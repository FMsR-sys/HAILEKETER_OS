#ifndef PIT_HPP
#define PIT_HPP

#include "io.hpp"

namespace pit
{
    void init(uint32_t hz);
    void on_irq();
    uint32_t ticks();
}

#endif