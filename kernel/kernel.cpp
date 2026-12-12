#include "vbe.hpp"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;

//如果他能跑就管住手
extern "C" void kernel_main()
{
    extern unsigned int __bss_start;
    extern unsigned int __bss_end;
    unsigned int *ptr = &__bss_start;
    unsigned int *end = &__bss_end;
    for (; ptr < end; ptr++)
    {
        *ptr = 0;
    }

    vbe::init();

    vbe::draw::clear(COLOR_GRAY);
    vbe::draw::rect_fill(100 , 100 , 100 , 100 , COLOR_RED);

    vbe::flush();

    while (true)
    {
        asm volatile("hlt");
    }
}
