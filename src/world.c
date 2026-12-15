/* world.c — 天空渐变、日夜循环、视差背景 */
#include "world.h"
#include "render.h"
#include <math.h>
#include <string.h>

void world_init(World* w)
{
    memset(w, 0, sizeof(*w));
    w->cycleT = 0.15f;   /* 从清晨开始 */
}

void world_update(World* w, float dt, float speed)
{
    w->cycleT += dt / WORLD_CYCLE_S;
    if (w->cycleT >= 1.f) w->cycleT -= 1.f;
    w->scrollFar    += speed * 0.12f * dt;
    w->scrollMid    += speed * 0.30f * dt;
    w->scrollGround += speed * dt;

    if (!w->starsInit) {
        for (int i = 0; i < 64; i++) {
            w->starX[i] = randf(0, SCREEN_W);
            w->starY[i] = randf(10, 300);
            w->starR[i] = randf(0.8f, 2.2f);
        }
        w->starsInit = true;
    }
}

/* 四段色彩关键帧：0 清晨、0.25 白昼、0.5 日落、0.75 夜、1=0 循环 */
typedef struct { Color top, bot, sun; } SkyKeys;
static const SkyKeys KEYS[5] = {
    { {255,183,120}, {255,236,190}, {255,214,140} },  /* 0.00 清晨 */
    { {120,196,255}, {210,240,255}, {255,244,180} },  /* 0.25 白昼 */
    { {255,120, 90}, {255,196,120}, {255,140, 80} },  /* 0.50 日落 */
    { { 12, 16,  46}, { 40, 48, 96}, {230,235,255} }, /* 0.75 夜   */
    { {255,183,120}, {255,236,190}, {255,214,140} },  /* 1.00 = 0  */
};

static void sky_at(float t, Color* top, Color* bot, Color* sun)
{
    float seg = t * 4.f;
    int i = (int)seg;
    if (i > 3) i = 3;
    float f = seg - i;
    *top = color_lerp(KEYS[i].top, KEYS[i + 1].top, f);
    *bot = color_lerp(KEYS[i].bot, KEYS[i + 1].bot, f);
    *sun = color_lerp(KEYS[i].sun, KEYS[i + 1].sun, f);
}

static float night_amount(float t)
{
    /* 0.6..0.95 为夜晚 */
    if (t < 0.55f) return 0.f;
    if (t < 0.70f) return (t - 0.55f) / 0.15f;
    if (t < 0.90f) return 1.f;
    return 1.f - (t - 0.90f) / 0.10f;
}

void world_draw_background(World* w)
{
    Color top, bot, sun;
    sky_at(w->cycleT, &top, &bot, &sun);
    float night = night_amount(w->cycleT);

    /* 天空 */
    r_rect_grad(0, 0, SCREEN_W, GROUND_Y, top, bot);

    /* 星星（夜里淡入，微微闪烁） */
    if (night > 0.05f) {
        for (int i = 0; i < 64; i++) {
            float tw = 0.6f + 0.4f * sinf(w->cycleT * 400.f + i * 1.7f);
            r_circle(w->starX[i], w->starY[i], w->starR[i],
                     color_rgba(255, 255, 240, (uint8_t)(180 * night * tw)));
        }
    }

    /* 太阳 / 月亮：横越天空 */
    float orbit = w->cycleT * 2.f * 3.14159f * 2.f;
    float sx = SCREEN_W * 0.5f + cosf(orbit - 1.57f) * SCREEN_W * 0.42f;
    float sy = 340.f - sinf(orbit - 1.57f) * 260.f;
    if (night < 0.5f) {
        /* 太阳：光晕 + 本体 */
        r_circle(sx, sy, 46, color_alpha(sun, 0.25f));
        r_circle(sx, sy, 30, color_alpha(sun, 0.9f));
    } else {
        r_circle(sx, sy, 24, color_rgba(235, 240, 255, (uint8_t)(220 * night)));
        r_circle(sx - 8, sy - 6, 20, color_rgba(top.r, top.g, top.b, (uint8_t)(200 * night)));
    }

    /* 远山（两层视差，颜色随日夜） */
    Color farCol  = color_lerp(color_rgb(150, 130, 170), color_rgb(30, 34, 70), night);
    Color midCol  = color_lerp(color_rgb(110, 96, 130),  color_rgb(22, 26, 56),  night);

    float period = 420.f;
    for (int i = -1; i < 5; i++) {
        float bx = fmodf(-w->scrollFar, period) + i * period;
        float pts[8];
        pts[0] = bx;            pts[1] = GROUND_Y;
        pts[2] = bx + period*0.5f; pts[3] = GROUND_Y - 190.f - 40.f * sinf(i * 2.3f);
        pts[4] = bx + period;   pts[5] = GROUND_Y;
        r_poly(pts, 3, color_alpha(farCol, 0.75f));
    }
    for (int i = -1; i < 6; i++) {
        float bx = fmodf(-w->scrollMid, 300.f) + i * 300.f;
        float pts[8];
        pts[0] = bx;              pts[1] = GROUND_Y;
        pts[2] = bx + 150.f;      pts[3] = GROUND_Y - 110.f - 30.f * sinf(i * 3.7f);
        pts[4] = bx + 300.f;      pts[5] = GROUND_Y;
        r_poly(pts, 3, color_alpha(midCol, 0.85f));
    }

    /* 地面 */
    r_rect_grad(0, GROUND_Y, SCREEN_W, SCREEN_H - GROUND_Y,
                color_lerp(color_rgb(214, 178, 128), color_rgb(70, 62, 82), night),
                color_lerp(color_rgb(180, 140, 96),  color_rgb(48, 44, 64),  night));
    r_rect(0, GROUND_Y, SCREEN_W, 3,
           color_lerp(color_rgb(240, 210, 160), color_rgb(110, 100, 130), night));

    /* 地面滚动纹理：短横线模拟碎石 */
    Color dashCol = color_lerp(color_rgb(160, 124, 84), color_rgb(60, 54, 76), night);
    for (int i = 0; i < 24; i++) {
        float dx = fmodf((float)i * 173.f - w->scrollGround * (0.8f + 0.4f * ((i * 37 % 10) / 10.f)),
                         SCREEN_W + 100.f) - 50.f;
        float dy = GROUND_Y + 14.f + (float)((i * 53) % 70);
        r_rect(dx, dy, 18.f + (float)((i * 29) % 30), 2.5f, dashCol);
    }
}

Color world_ambient_tint(World* w, Color base)
{
    float night = night_amount(w->cycleT);
    return color_lerp(base, color_rgb(base.r / 3, base.g / 3, base.b / 2 + 20),
                      night * 0.45f);
}