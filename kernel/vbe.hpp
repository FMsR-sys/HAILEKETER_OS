#ifndef VBE_HPP
#define VBE_HPP

#define SCREEN_WIDTH 1024
#define SCREEN_HEIGHT 768

#define M_BUFFER_ADDR 0x700000  //7-10MB使用
#define M_BUFFER_SIZE (SCREEN_WIDTH * SCREEN_HEIGHT * 4u)

#define RGB(r , g , b) ((0u) | ((r) << 16) | ((g) << 8) | (b))
#define COLOR_RED    RGB(255 , 0 , 0)
#define COLOR_ORANGE RGB(255 , 165 , 0)
#define COLOR_YELLOW RGB(255 , 255 , 0)
#define COLOR_GREEN  RGB(0 , 255 , 0)
#define COLOR_CYAN   RGB(0 , 255 , 255)
#define COLOR_BLUE   RGB(0 , 0 , 255)
#define COLOR_PURPLE RGB(128 , 0 , 128)
#define COLOR_GRAY   RGB(128 , 128 , 128)   // 浅灰
#define COLOR_DGRAY  RGB(64 , 64 , 64)      // 深灰
#define COLOR_BLACK  RGB(0 , 0 , 0)
#define COLOR_WHITE  RGB(255 , 255 , 255)

#define TEXT_X (SCREEN_WIDTH / 8)           //128列
#define TEXT_Y (SCREEN_HEIGHT / 16)         //48行

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;

struct text
{
    char c;       //字符（'\0'表示为空）
    uint32_t fg;  //前景色
    uint32_t bg;  //后景色
};

struct pos
{
    int x;
    int y;
};

namespace vbe
{
    void init();
    void flush();  //后台缓冲复制到显存，刷新
    void flush_rect(uint32_t x , uint32_t y , uint32_t w , uint32_t h);
    void wait_vsync();

    namespace draw
    {
        void pixel(int x , int y , uint32_t color);

        void hline(int x , int y , int w , uint32_t color);
        void vline(int x , int y , int w , uint32_t color);

        void rect_fill(int x , int y , int w , int h , uint32_t color);
        void rect(int x , int y , int w , int h , uint32_t color);

        void clear(uint32_t color);

        namespace text
        {
            void __char__(int x , int y , char c , uint32_t fg , uint32_t bg);
            void __string__(int x , int y , const char* s , uint32_t fg , uint32_t bg);
            void __clear__();

            void __flush__();
        }
    }

    extern bool vbe_init;

    // 是否支持 AVX（init 时探测并缓存）
    bool avx_available();
}

#endif

//m_buffer是缓冲区的，buffer是真显存