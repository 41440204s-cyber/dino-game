/* util.h — 共用小工具：矩形、向量、隨機數、線性插值 */
#ifndef UTIL_H
#define UTIL_H

#include <stdbool.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>

/* 軸對齊邊界盒（世界座標，邏輯像素） */
typedef struct {
    float x, y, w, h;
} Rect;

static inline float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

static inline float randf(float lo, float hi)
{
    return lo + (hi - lo) * ((float)rand() / (float)RAND_MAX);
}

static inline int randi(int lo, int hi)
{
    return lo + rand() % (hi - lo + 1);
}

static inline bool rect_overlap(Rect a, Rect b)
{
    return a.x < b.x + b.w && a.x + a.w > b.x &&
           a.y < b.y + b.h && a.y + a.h > b.y;
}

static inline float rect_cx(const Rect r) { return r.x + r.w * 0.5f; }
static inline float rect_cy(const Rect r) { return r.y + r.h * 0.5f; }
static inline float rect_right(const Rect r) { return r.x + r.w; }
static inline float rect_bottom(const Rect r) { return r.y + r.h; }

/* 初始化隨機數種子（程式啟動時呼叫一次） */
static inline void util_seed(void)
{
    srand((unsigned)time(NULL));
}

#endif /* UTIL_H */
