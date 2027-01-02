#include "dirty.hpp"
#include "vbe.hpp"

static const uint32_t MAX_RECTS = 64;     //最多64个矩形
static const uint32_t MERGE_GAP = 16;     //合并小于等于16像素间距的矩形

static dirty::Rect g_rects[MAX_RECTS];  //定义静态数组
static uint32_t g_count = 0;                 //矩形数量
static bool g_full = false;             //整屏都要刷

//内部小工具
static bool caijian(dirty::Rect& r)     //把矩形裁剪进屏幕内，返回false为完全在屏幕外
{
    if (r.h <= 0 || r.w <= 0)
    {
        return false;
    }

    uint32_t x1 = r.x + r.w;
    uint32_t y1 = r.y + r.h;

    if (r.x < 0)        //裁剪
    {
        r.x = 0;
    }
    if (r.y < 0)
    {
        r.y = 0;
    }
    if (x1 > SCREEN_WIDTH)
    {
        x1 = SCREEN_WIDTH;
    }
    if (y1 > SCREEN_HEIGHT)
    {
        y1 = SCREEN_HEIGHT;
    }

    r.w = x1 - r.x;
    r.h = y1 - r.y;

    return (r.w > 0 && r.h > 0);
}

static bool xiangjiao(const dirty::Rect a , const dirty::Rect b)      //两个矩形是否相交或达到MERGE_GAP
{
    if (a.x - MERGE_GAP >= b.x + b.w)
    {
        goto A;
    }
    if (b.x - MERGE_GAP >= a.x + a.w)
    {
        goto A;
    }
    if (a.y - MERGE_GAP >= b.y + b.h)
    {
        goto A;
    }
    if (b.y - MERGE_GAP >= a.y + a.h)
    {
        goto A;
    }

    return true;
A:
    return false;
}

static void bingjin(dirty::Rect a , const dirty::Rect b)                 //把b合并进a
{
    uint32_t x0 = (a.x < b.x) ? a.x : b.x;
    uint32_t y0 = (a.y < b.y) ? a.y : b.y;
    uint32_t x1 = (a.x + a.w > b.x + b.w) ? (a.x + a.w) : (b.x + b.w);
    uint32_t y1 = (a.y + a.h > b.y + b.h) ? (a.y + a.h) : (b.y + b.h);

    a.x = x0;
    a.y = y0;
    
    a.w = x1 - x0;
    a.h = y1 - y0;
}

//对外函数
void dirty::mark(const uint32_t x , const uint32_t y , const uint32_t w , const uint32_t h)
{
    if (g_full)          //已全屏
    {
        return;
    }

    Rect r = {x , y , w , h};

    if (!caijian(r))      //裁剪后为空
    {
        return;
    }

    for (uint32_t i = 0 ; i < g_count ; i++)    //尝试并进已有矩形
    {
        if (xiangjiao(g_rects[i] , r))
        {
            bingjin(g_rects[i] , r);
            i = -1;      //重扫
        }
    }

    if (g_count < MAX_RECTS)     //防越位
    {
        g_rects[g_count++] = r;
    }
    else
    {
        g_full = true;      //全屏重绘
        g_count = 0;
    }
}

void dirty::mark_all()
{
    g_full = true;
    g_count = 0;
}

void dirty::each(each_fn fn)
{
    if (g_full)
    {
        fn(0 , 0 , SCREEN_WIDTH , SCREEN_HEIGHT);    //全屏
        return;
    }
    else
    {
        for (uint32_t i = 0 ; i < g_count ; i++)
        {
            fn(g_rects[i].x , g_rects[i].y , g_rects[i].w , g_rects[i].h);
        }
    }
}

void dirty::clear()
{
    g_count = 0;
    g_full = false;
}

int dirty::debug::count()
{
    return g_full ? -1 : g_count;
}