#include "vbe.hpp"
#include "idt.hpp"
#include "pic.hpp"
#include "isr.hpp"
#include "pit.hpp"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;

static void console_entry();   // 前置声明（定义在下方）

// 强制把 kernel_main 放到 .text.entry 段（linker.ld 里排最前），
// 防止 -O3 的重排把它挤到 0x20000 之后（boot2 硬跳 0x20000）
extern "C" void __attribute__((section(".text.entry"))) kernel_main()
{
    extern unsigned int __bss_start;
    extern unsigned int __bss_end;
    unsigned int *ptr = &__bss_start;
    unsigned int *end = &__bss_end;
    for (; ptr < end; ptr++)
    {
        *ptr = 0;
    }

    // ---- 硬件初始化 ----
    vbe::init();

    idt::init();
    pic::remap(0x20, 0x28);
    pic::unmask(0);
    isr::init();
    pit::init(60);
    isr::add_handler(0, pit::on_irq);

    asm volatile("sti");

    // ---- 开机自检 + 控制台 ----
    console_entry();
}

// ============================================================
// 控制台（放在 kernel_main 之后，避免被链接器排到 0x20000）
// ============================================================

// 打印一行自检结果
//   row   : 行号（0 ~ TEXT_Y-1）
//   name  : 检查项名称
//   ok    : true = OK，false = FAIL
// 颜色：OK 绿色，FAIL 红色
static void post_line(int row , const char* name , bool ok)
{
    // [ OK ] 或 [FAIL]
    if (ok)
    {
        vbe::draw::text::__string__(0, row, "[ OK ] ", COLOR_GREEN, COLOR_BLACK);
    }
    else
    {
        vbe::draw::text::__string__(0, row, "[FAIL] ", COLOR_RED, COLOR_BLACK);
    }

    vbe::draw::text::__string__(7, row, name, COLOR_WHITE, COLOR_BLACK);
}

// 读取 IDTR，看 IDT 有没有被装进去
static bool idt_loaded()
{
    struct
    {
        uint16_t limit;
        uint32_t base;
    } __attribute__((packed)) idtr;

    asm volatile("sidt %0" : "=m"(idtr));

    // limit 应该是 256*8-1 = 2047，base 非 0
    return (idtr.limit == 2047) && (idtr.base != 0);
}

// 读 CR0，确认进了保护模式（PE 位）
static bool in_prot_mode()
{
    uint32_t cr0;
    asm volatile("mov %%cr0, %0" : "=r"(cr0));
    return (cr0 & 1u) != 0;
}

// 检查 PIC 是否已重映射：读主片掩码，确认 IRQ0 是被放行的（bit0 = 0）
static bool pic_ok()
{
    uint8_t mask = io::read_uint8(0x21);
    return (mask & 1u) == 0;   // IRQ0 没被屏蔽
}

// 检查 PIT 在走：短时间忙等，看 ticks() 有没有涨
static bool pit_running()
{
    uint32_t t0 = pit::ticks();
    for (uint32_t i = 0; i < 2000000; i++)
    {
        if (pit::ticks() != t0) return true;
        asm volatile("pause");
    }
    return false;
}

// 控制台入口：自检 → 画界面 → 进主循环
static void console_entry()
{
    vbe::draw::clear(COLOR_BLACK);
    vbe::draw::text::__clear__();

    // ---- 自检项 ----
    int row = 2;

    post_line(row++, "protected mode", in_prot_mode());
    post_line(row++, "vbe init",       vbe::vbe_init);
    post_line(row++, "idt loaded",     idt_loaded());
    post_line(row++, "avx",            vbe::avx_available());
    post_line(row++, "pic mapped",     pic_ok());
    post_line(row++, "pit running",    pit_running());

    // ---- 状态栏（行 0）----
    vbe::draw::text::__string__(0, 0, "HAILEKETER OS", COLOR_WHITE, COLOR_BLUE);

    // ---- 分隔线 ----
    vbe::draw::hline(0, 152, SCREEN_WIDTH, COLOR_DGRAY);
    vbe::draw::hline(0, 760, SCREEN_WIDTH, COLOR_DGRAY);

    // ---- 底部输入行提示 ----
    vbe::draw::text::__string__(0, 47, "> ", COLOR_GREEN, COLOR_BLACK);

    // ---- 把内容画到后台缓冲并刷屏 ----
    vbe::draw::text::__flush__();
    vbe::flush();

    // ---- 主循环：目前没事干，hlt 睡觉 ----
    while (true)
    {
        asm volatile("hlt");
    }
}
