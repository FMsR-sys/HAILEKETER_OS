#include "vbe.hpp"
#include "io.hpp"
#include "font.hpp"

static uint32_t* buffer = nullptr;  // 显存起始（32bpp：一个 uint32_t 一个像素）
static uint32_t  pitch  = 0;        // 每行字节数
bool vbe::vbe_init = false;
static uint32_t* m_buffer = nullptr;

static text g_cells[TEXT_Y][TEXT_X];
static pos g_changed[1024];             //标记需要重绘的区域
static int g_changed_count = 0;                 //需要重绘的数量
static bool g_text_full = false;                //全屏重绘

// AVX 是否可用（在 init 里查一次并缓存）
static bool g_has_avx = false;

// 检查 CPU 是否支持 AVX。
// 注意：光有 CPU 硬件支持还不够，操作系统必须已经设置
// CR4.OSXSAVE 并让 XCR0 的 bit1/bit2 处于开启状态，
// 否则执行 vmovdqa（YMM）会 #UD。
static bool has_avx()
{
    uint32_t eax, ebx, ecx, edx;

    asm volatile("cpuid"
                 : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                 : "a"(1));

    if ((ecx & (1u << 28)) == 0)   // CPUID.1:ECX.bit28 = AVX
    {
        return false;
    }

    if ((ecx & (1u << 27)) == 0)   // bit27 = OSXSAVE（OS 开了 xsave）
    {
        return false;
    }

    // 读 XCR0，确认 OS 真的开启了 SSE(bit1) 和 AVX(bit2)
    uint32_t xcr0_lo, xcr0_hi;
    asm volatile("xgetbv"
                 : "=a"(xcr0_lo), "=d"(xcr0_hi)
                 : "c"(0));
    if ((xcr0_lo & 0x6u) != 0x6u)
    {
        return false;
    }

    return true;
}

void vbe::init()
{
    // boot2 设完模式后会把真实参数放在这几个地址
    uint32_t pb_addr = *((uint32_t*)0x8000);  // LFB 物理地址
    uint32_t p       = *((uint32_t*)0x8004);  // pitch 每行字节数
    uint32_t w       = *((uint32_t*)0x8008);  // 宽度
    uint32_t h       = *((uint32_t*)0x800C);  // 高度

    vbe::vbe_init = false;

    if (pb_addr == 0 || p == 0 || w == 0 || h == 0)
    {
        return;
    }

    if (p != w * 4)
    {
        return;
    }

    buffer = (uint32_t*)pb_addr;
    pitch  = p;
    m_buffer = (uint32_t*)M_BUFFER_ADDR;

    // 查一次 AVX 支持并缓存（每次 flush 都 cpuid 太慢）
    g_has_avx = has_avx();

    vbe::vbe_init = true;
}

void vbe::draw::pixel(int x , int y , uint32_t color)  //画单个像素
{
    if (vbe::vbe_init == false)
    {
        return;
    }

    if (x < 0 || x >= SCREEN_WIDTH || y < 0 || y >= SCREEN_HEIGHT)
    {
        return;
    }

    // 后台缓冲是普通内存，按 SCREEN_WIDTH 紧凑排列，没有行尾 padding。
    // 不要用 pitch/4：那是显存的步长，两者不等时会错位。
    m_buffer[(uint32_t)y * SCREEN_WIDTH + (uint32_t)x] = color;
}

static inline void cp(uint32_t* dst, const uint32_t* src, uint32_t count)
{
    uint32_t qwords = count / 4;
    uint32_t remain = count % 4;

    asm volatile(
        "1:\n"
        "movdqa (%1), %%xmm0\n"
        "movdqa %%xmm0, (%0)\n"
        "add $16, %1\n"
        "add $16, %0\n"
        "dec %2\n"
        "jnz 1b\n"
        : "+r"(dst), "+r"(src), "+r"(qwords)
        :
        : "memory"
    );


    // 尾部不足 16 字节的部分
    for (uint32_t i = 0; i < remain; i++) dst[i] = src[i];
}

// ============================================================
// AVX 版拷贝：每条 vmovdqa 搬 32 字节（YMM），比 SSE2 少一半指令。
// 只有 has_avx() 为真时才会被调用。
// ============================================================
static inline void cp_avx(uint32_t* dst, const uint32_t* src, uint32_t count)
{
    // 每轮 8 个像素 = 32 字节
    uint32_t qwords = count / 8;
    uint32_t remain = count % 8;

    asm volatile(
        "1:\n"
        "vmovdqa (%1), %%ymm0\n"
        "vmovdqa %%ymm0, (%0)\n"
        "add $32, %1\n"
        "add $32, %0\n"
        "dec %2\n"
        "jnz 1b\n"
        : "+r"(dst), "+r"(src), "+r"(qwords)
        :
        : "memory"
    );

    // 尾部不足 32 字节的部分：用 SSE2（16 字节一轮）再收尾
    if (remain >= 4)
    {
        asm volatile(
            "movdqa (%1), %%xmm0\n"
            "movdqa %%xmm0, (%0)\n"
            : "+r"(dst), "+r"(src)
            :
            : "memory"
        );
        remain -= 4;
    }
    for (uint32_t i = 0; i < remain; i++) dst[i] = src[i];

    // AVX 要求退出前清一下 ymm 状态（避免与旧版 SSE 混用时变慢，
    // 也让 YMM 寄存器回到"未初始化"状态）
    asm volatile("vzeroupper" : : : "memory");
}

// 决定用哪个拷贝函数：有 AVX 走 YMM，否则回退 SSE2
static inline void cp_dispatch(uint32_t* dst, const uint32_t* src, uint32_t count)
{
    if (g_has_avx)
    {
        cp_avx(dst, src, count);
    }
    else
    {
        cp(dst, src, count);
    }
}

void vbe::flush()
{
    if (vbe::vbe_init != true)
    {
        return;
    }

    uint32_t stride = pitch / 4;

    if (stride == (uint32_t)SCREEN_WIDTH)
    {
        cp_dispatch(buffer, m_buffer, (uint32_t)SCREEN_WIDTH * SCREEN_HEIGHT);
    }
    else
    {
        // pitch 带行尾 padding，只能逐行拷
        for (int y = 0 ; y < SCREEN_HEIGHT ; y++)
        {
            cp_dispatch(buffer + y * stride, m_buffer + y * SCREEN_WIDTH, SCREEN_WIDTH);
        }
    }
}

void vbe::draw::hline(int x , int y , int w , uint32_t color)  //画横向横线，@x @y坐标,@w长度
{
    if (vbe::vbe_init != true)
    {
        return;
    }

    if (y < 0 || y >= SCREEN_HEIGHT)  //整行越界
    {
        return;
    }

    if (w <= 0)
    {
        return;
    }

    if (x >= SCREEN_WIDTH)
    {
        return;
    }

    int x0 = x;
    int x1 = x + w;

    if (x0 < 0)
    {
        x0 = 0;
    }

    if (x1 > SCREEN_WIDTH)
    {
        x1 = SCREEN_WIDTH;
    }

    if (x0 >= x1)
    {
        return;
    }

    int count = x1 - x0;   //实际像素数

    uint32_t* dst = m_buffer + y * SCREEN_WIDTH + x0;

    asm volatile("cld\n"
                 "rep stosl\n"
                 : "+D"(dst), "+c"(count)
                 : "a"(color)
                 : "memory");  //写入
}

void vbe::draw::vline(int x , int y , int w , uint32_t color)
{
    if (vbe::vbe_init != true)
    {
        return;
    }

    if (x < 0 || x >= SCREEN_WIDTH)
    {
        return;
    }

    if (w <= 0)
    {
        return;
    }

    if (y >= SCREEN_HEIGHT)
    {
        return;
    }

    int y0 = y;
    int y1 = y + w;

    if (y0 < 0)
    {
        y0 = 0;
    }

    if (y1 > SCREEN_HEIGHT)
    {
        y1 = SCREEN_HEIGHT;
    }

    if (y0 >= y1)
    {
        return;
    }

    for (int i = y0 ; i < y1 ; i++)  //写入
    {
        m_buffer[i * SCREEN_WIDTH + x] = color;
    }
}

void vbe::draw::rect_fill(int x , int y , int w , int h , uint32_t color)  //画实心矩形,@x @y初始位置，@w @h宽和高
{
    if (vbe::vbe_init != true)
    {
        return;
    }

    if (w <= 0 || h <= 0)
    {
        return;
    }

    int y0 = y, y1 = y + h;

    if (y0 < 0)
    {
        y0 = 0;
    }

    if (y1 > SCREEN_HEIGHT)
    {
        y1 = SCREEN_HEIGHT;
    }

    for (int i = y0; i < y1; i++)
    {
        hline(x , i , w , color);
    }
}

void vbe::draw::clear(uint32_t color)
{
    if (vbe::vbe_init != true)
    {
        return;
    }

    uint32_t* dst = m_buffer;
    uint32_t  count = (uint32_t)SCREEN_WIDTH * SCREEN_HEIGHT;

    asm volatile("cld\n"
                 "rep stosl\n"
                 : "+D"(dst), "+c"(count)
                 : "a"(color)
                 : "memory");
}

void vbe::wait_vsync()
{
    uint32_t timeout = 50000000;

    uint8_t cur = io::read_uint8(0x3DA) & 0x08;
    while (((io::read_uint8(0x3DA) & 0x08) == cur) && --timeout) {}
}

void vbe::draw::text::__char__(int x , int y , char c , uint32_t fg , uint32_t bg)  //坐标，c字符，fg，bg前景色和后景色
{
    if (x < 0 || x >= TEXT_X)    //防越界保护 
    {
        return;
    }

    if (y < 0 || y >= TEXT_Y)
    {
        return;
    }

    g_cells[y][x].c = c;   //更新状态
    g_cells[y][x].fg = fg;
    g_cells[y][x].bg = bg;

    if (g_changed_count < 1024)
    {
        g_changed[g_changed_count].x = x;   //标记重绘
        g_changed[g_changed_count].y = y;
        g_changed_count++;
    }
    else
    {
        g_text_full = true;           //标记全屏重绘
    }
}

static void draw_cell(int x , int y)    //画一个格子（x 列、y 行）
{
    int x1 = x * 8;      // 列 → 像素 x
    int y1 = y * 16;     // 行 → 像素 y

    // 数组是 g_cells[行][列]，所以这里是 [y][x]
    text cell = g_cells[y][x];

    int idx = (unsigned char)cell.c - 0x20;
    if (idx < 0 || idx >= 95)
    {
        idx = '?' - 0x20;
    }

    const unsigned char* __temp__a = &FONT[idx*16];

    for (int __temp__b = 0 ; __temp__b < 16 ; __temp__b++)
    {
        unsigned char bits = __temp__a[__temp__b];

        for (int __temp__c = 0 ; __temp__c < 8 ; __temp__c++)
        {
            uint32_t color = (bits & (0x80 >> __temp__c)) ? cell.fg : cell.bg;
            vbe::draw::pixel(x1 + __temp__c , y1 + __temp__b , color);
        }
    }
}

void vbe::draw::text::__flush__()
{
    if (!vbe_init)
    {
        return;
    }

    if (g_text_full)
    {
        //全屏重绘
        for (int __temp__d = 0 ; __temp__d < TEXT_Y ; __temp__d++)
        {
            for (int __temp__e = 0 ; __temp__e < TEXT_X ; __temp__e++)
            {
                draw_cell(__temp__e , __temp__d);
            }
        }
        g_text_full = false;
    }
    else
    {
        for (int __temp__f = 0 ; __temp__f < g_changed_count ; __temp__f++)
        {
            draw_cell(g_changed[__temp__f].x , g_changed[__temp__f].y);
        }
    }

    g_changed_count = 0;  //清零

    /*uint32_t __temp__g = pitch / 4;
    if (__temp__g == (uint32_t)SCREEN_WIDTH)
    {
        cp_dispatch(buffer , m_buffer , SCREEN_HEIGHT * SCREEN_WIDTH);
    }
    else
    {
        for (int __temp__h = 0 ; __temp__h < SCREEN_HEIGHT ; __temp__h++)
        {
            cp_dispatch(buffer + __temp__h * __temp__g , m_buffer + __temp__h * SCREEN_WIDTH , SCREEN_WIDTH);
        }
    }*/
}