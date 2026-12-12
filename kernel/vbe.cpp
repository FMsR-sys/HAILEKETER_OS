#include "vbe.hpp"
#include "io.hpp"

static uint32_t* buffer = nullptr;  // 显存起始（32bpp：一个 uint32_t 一个像素）
static uint32_t  pitch  = 0;        // 每行字节数
bool vbe::vbe_init = false;
static uint32_t* m_buffer = nullptr;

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

static bool has_sse2()
{
    uint32_t eax , edx;
    asm volatile("mov $1, %%eax\n cpuid"
                 : "=a"(eax), "=d"(edx) : : "ebx", "ecx");
    return (edx & (1u << 26)) != 0;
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

void vbe::flush()
{
    if (vbe::vbe_init != true)
    {
        return;
    }

    uint32_t stride = pitch / 4;

    if (stride == (uint32_t)SCREEN_WIDTH)
    {
        cp(buffer, m_buffer, (uint32_t)SCREEN_WIDTH * SCREEN_HEIGHT);
    }
    else
    {
        // pitch 带行尾 padding，只能逐行拷
        for (int y = 0 ; y < SCREEN_HEIGHT ; y++)
        {
            cp(buffer + y * stride, m_buffer + y * SCREEN_WIDTH, SCREEN_WIDTH);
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