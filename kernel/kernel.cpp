#include "vbe.hpp"
#include "idt.hpp"
#include "pic.hpp"
#include "isr.hpp"
#include "pit.hpp"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;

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
    vbe::draw::clear(COLOR_BLACK);
    vbe::flush();

    idt::init();
    pic::remap(0x20, 0x28);
    pic::unmask(0);
    isr::init();
    pit::init(60);
    isr::add_handler(0, pit::on_irq);

    asm volatile("sti");

    uint32_t last = pit::ticks();

    while (true)
    {
        uint32_t now = pit::ticks();

        if (now != last)
        {
            last = now;

            vbe::draw::text::__char__(0 , 0 , 'H' , COLOR_WHITE , COLOR_BLACK);

            vbe::draw::text::__flush__();

            vbe::wait_vsync();
            vbe::flush();
        }

        asm volatile("hlt");
    }
}

static void debug_vbe(uint32_t now)
{
    for (int y = 0; y < SCREEN_HEIGHT; y++)  //渐变
            {
                uint32_t r = (y * 255 / SCREEN_HEIGHT + now) & 0xFF;
                uint32_t g = ((y * 2) + (now / 2)) & 0xFF;
                uint32_t b = 255 - ((y + (now / 2)) & 0xFF);
                vbe::draw::hline(0, y, SCREEN_WIDTH, RGB(r, g, b));
            }
}