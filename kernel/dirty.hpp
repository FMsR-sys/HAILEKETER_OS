#ifndef DIRTY_HPP
#define DIRTY_HPP

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;

namespace dirty
{
    struct Rect     //矩形，脏矩形区域用
    {
        uint32_t x , y , w , h;
    };
    
    void mark(const uint32_t x , const uint32_t y , const uint32_t w ,const uint32_t h);     //标记一块脏区域
    void mark_all();                                                                         //标记整屏

    // 遍历所有脏区域，对每个调用 fn(x, y, w, h)
    // fn 的类型：void (*)(int, int, int, int)
    typedef void (*each_fn)(uint32_t x , uint32_t y , uint32_t w , uint32_t h);
    void each(each_fn fn);

    void clear();           //清除所有脏区域

    namespace debug
    {
        int count();   //脏矩形数量
    }
}

#endif