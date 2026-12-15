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
    w->seasonM      += speed * dt * METERS_PER_PX;  /* 四季推進：依奔跑距離累計公尺 */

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
    /* 關鍵幀表為三值初始化（a=0），天空色必須不透明，
       否則 r_rect_grad 會因 alpha=0 整個跳過、天空無法繪製 */
    top->a = bot->a = sun->a = 255;
}

static float night_amount(float t)
{
    /* 0.6..0.95 为夜晚 */
    if (t < 0.55f) return 0.f;
    if (t < 0.70f) return (t - 0.55f) / 0.15f;
    if (t < 0.90f) return 1.f;
    return 1.f - (t - 0.90f) / 0.10f;
}

/* =========================================================
 *  四季系統：隨奔跑距離推進（春→夏→秋→冬，循環）
 *  相鄰季節間以 smoothstep 補間，確保色彩漸層過渡、無硬跳躍
 * ========================================================= */
static const SeasonPalette SEASONS[4] = {
    /* 春：嫩綠 + 櫻花紅 */
    { {140,200,245}, {255,230,235}, {255,240,190},
      { 44, 42, 92}, { 96, 78,120},
      {216,198,162}, {104,158, 96},
      {208,188,142}, {172,148,106}, {238,216,172},
      {152,126, 90}, {168,136, 96},
      {126,196,116}, {156,134,176},
      { 70, 66,120} },
    /* 夏：亮藍 + 深翡翠（接近原始美術基調） */
    { { 86,170,255}, {200,238,255}, {255,246,190},
      { 12, 16, 46}, { 40, 48, 96},
      {226,194,152}, { 52,128, 76},
      {214,178,128}, {180,140, 96}, {240,210,160},
      {148,114, 78}, {160,124, 84},
      { 82,168, 96}, {150,130,170},
      { 40, 48, 96} },
    /* 秋：金黃 + 楓紅 + 暖橙 */
    { {252,186,110}, {255,228,176}, {255,200,120},
      { 48, 26, 62}, {110, 56, 64},
      {222,184,132}, {196,112, 52},
      {208,168,112}, {170,130, 86}, {234,198,142},
      {152,112, 72}, {166,124, 82},
      {200,124, 62}, {172,122,142},
      {122, 62, 54} },
    /* 冬：雪白 + 冰藍 + 冷灰 */
    { {188,214,236}, {236,244,250}, {244,246,250},
      { 26, 22, 58}, { 56, 50,100},
      {224,230,238}, {122,142,152},
      {228,234,240}, {198,206,216}, {246,250,252},
      {172,180,192}, {184,192,202},
      {142,172,182}, {142,152,182},
      { 62, 56,122} },
};

float season_phase(float meters)
{
    float p = fmodf(meters / SEASON_LEN_M, 4.f);
    if (p < 0.f) p += 4.f;
    return p;
}

/* 調色盤色彩恆為不透明：color_lerp 會一併內插 alpha，而三值初始化表 a=0，
   若直接內插會使地面/碎石/短橫線等直接繪製的物件在白晝變全透明，故強制回填 255 */
static Color lerp_opaque(Color a, Color b, float t)
{
    Color c = color_lerp(a, b, t);
    c.a = 255;
    return c;
}

SeasonPalette season_palette(float phase)
{
    int i = (int)phase;
    if (i > 3) i = 3;
    float f = phase - (float)i;
    f = f * f * (3.f - 2.f * f);   /* smoothstep：季節交接更緩慢平滑 */
    const SeasonPalette* a = &SEASONS[i];
    const SeasonPalette* b = &SEASONS[(i + 1) & 3];
    SeasonPalette o;
    o.skyTopDay    = lerp_opaque(a->skyTopDay,    b->skyTopDay,    f);
    o.skyBotDay    = lerp_opaque(a->skyBotDay,    b->skyBotDay,    f);
    o.sunDay       = lerp_opaque(a->sunDay,       b->sunDay,       f);
    o.skyTopNight  = lerp_opaque(a->skyTopNight,  b->skyTopNight,  f);
    o.skyBotNight  = lerp_opaque(a->skyBotNight,  b->skyBotNight,  f);
    o.dune         = lerp_opaque(a->dune,         b->dune,         f);
    o.bush         = lerp_opaque(a->bush,         b->bush,         f);
    o.groundTop    = lerp_opaque(a->groundTop,    b->groundTop,    f);
    o.groundBot    = lerp_opaque(a->groundBot,    b->groundBot,    f);
    o.groundLine   = lerp_opaque(a->groundLine,   b->groundLine,   f);
    o.stone        = lerp_opaque(a->stone,        b->stone,        f);
    o.dash         = lerp_opaque(a->dash,         b->dash,         f);
    o.plant        = lerp_opaque(a->plant,        b->plant,        f);
    o.accent       = lerp_opaque(a->accent,       b->accent,       f);
    o.nightTint    = lerp_opaque(a->nightTint,    b->nightTint,    f);
    return o;
}

Color season_plant_tint(float phase)
{
    SeasonPalette sp = season_palette(phase);
    return color_rgba(sp.plant.r, sp.plant.g, sp.plant.b, 120);
}

/*  Deterministic hash → [0,1)，用于程序化布置雲/石/灌叢 */
static float hash1(int n)
{
    float x = sinf(n * 127.1f) * 43758.5453f;
    return x - floorf(x);
}

/* 白雲：三片棉絮椭圆，随远景缓慢漂移，夜间变暗蓝 */
static void draw_clouds(const World* w, float night)
{
    Color cloudCol = color_lerp(color_rgb(255, 255, 255), color_rgb(88, 98, 140), night);
    float alpha = 0.62f - 0.30f * night;
    Color cc = color_alpha(cloudCol, alpha);
    const float span = SCREEN_W + 420.f;
    for (int i = 0; i < 6; i++) {
        float h1 = hash1(i * 7 + 1), h2 = hash1(i * 13 + 5);
        float rx = fmodf(h1 * span - w->scrollFar * 1.6f, span);
        if (rx < 0) rx += span;
        float cx = rx - 210.f;
        float cy = 56.f + h2 * 170.f;
        float cw = 44.f + h1 * 42.f;
        r_ellipse(cx, cy, cw, cw * 0.36f, cc);
        r_ellipse(cx - cw * 0.58f, cy + cw * 0.10f, cw * 0.52f, cw * 0.24f, cc);
        r_ellipse(cx + cw * 0.55f, cy + cw * 0.08f, cw * 0.56f, cw * 0.26f, cc);
        r_ellipse(cx + cw * 0.08f, cy - cw * 0.20f, cw * 0.48f, cw * 0.28f, cc);
    }
}

/* 远端沙丘：地平线上半埋的大椭圆，最慢视差、带雾感（色調隨季節） */
static void draw_dunes(const World* w, float night, const SeasonPalette* sp)
{
    Color duneCol = color_lerp(color_lerp(color_rgb(226, 194, 152), color_rgb(44, 48, 88), night),
                               sp->dune, 0.55f);
    for (int i = 0; i < 6; i++) {
        float rx = fmodf(hash1(i * 5 + 3) * 1560.f - w->scrollFar * 0.45f, 1560.f);
        if (rx < 0) rx += 1560.f;
        float dx = rx - 140.f;
        float dw = 190.f + hash1(i * 9 + 7) * 130.f;
        float dh = 42.f + hash1(i * 11 + 2) * 40.f;
        r_ellipse(dx, GROUND_Y + 8, dw, dh, color_alpha(duneCol, 0.42f));
    }
}

void world_draw_background(World* w)
{
    Color top, bot, sun;
    sky_at(w->cycleT, &top, &bot, &sun);
    float night = night_amount(w->cycleT);

    /* 四季融合：保留原日夜循環結構，疊上季節天空色（夜間染色更強，
       如冬季夜=冷紫藍、秋季黃昏=暖橙紅） */
    SeasonPalette sp = season_palette(season_phase(w->seasonM));
    float seasonW = 0.45f + 0.35f * night;
    Color sTop = color_lerp(sp.skyTopDay, sp.skyTopNight, night);
    Color sBot = color_lerp(sp.skyBotDay, sp.skyBotNight, night);
    top = color_lerp(top, sTop, seasonW);
    bot = color_lerp(bot, sBot, seasonW);
    sun = color_lerp(sun, sp.sunDay, 0.55f * (1.f - night));

    /* 天空 */
    r_rect_grad(0, 0, SCREEN_W, GROUND_Y, top, bot);

    /* 星星（夜里淡入，微微闪烁） */
    if (night > 0.05f) {
        for (int i = 0; i < 64; i++) {
            float tw = 0.6f + 0.4f * sinf(w->cycleT * 400.f + i * 1.7f);
            r_circle(w->starX[i], w->starY[i], w->starR[i],
                     color_rgba(255, 255, 240, (uint8_t)(180 * night * tw)));
        }
        /* 流星：每循环约 13 次、每次约 0.4 秒 */
        float sh = fmodf(w->cycleT * 13.f, 1.f);
        if (sh < 0.06f && night > 0.6f) {
            float k = sh / 0.06f;
            float stx = 160.f + k * 760.f;
            float sty = 46.f + k * 150.f;
            float sa = (1.f - k) * 210.f * night;
            r_capsule(stx, sty, stx - 64.f, sty - 20.f, 2.f,
                      color_rgba(255, 255, 240, (uint8_t)sa));
            r_circle(stx, sty, 2.4f, color_rgba(255, 255, 255, (uint8_t)sa));
        }
    }

    /* 太阳 / 月亮：横越天空 */
    float orbit = w->cycleT * 2.f * 3.14159f * 2.f;
    float sx = SCREEN_W * 0.5f + cosf(orbit - 1.57f) * SCREEN_W * 0.42f;
    float sy = 340.f - sinf(orbit - 1.57f) * 260.f;
    if (night < 0.5f) {
        /* 太阳：三层光晕 + 本体 */
        r_circle(sx, sy, 62, color_alpha(sun, 0.12f));
        r_circle(sx, sy, 46, color_alpha(sun, 0.25f));
        r_circle(sx, sy, 30, color_alpha(sun, 0.95f));
        r_circle(sx - 7, sy - 7, 15, color_rgba(255, 255, 245, 110));  /* 高光核 */
    } else {
        r_circle(sx, sy, 24, color_rgba(235, 240, 255, (uint8_t)(220 * night)));
        /* 环形山（亮面右下的暗斑） */
        uint8_t ca = (uint8_t)(110 * night);
        r_circle(sx + 7, sy - 3, 4.2f, color_rgba(196, 202, 228, ca));
        r_circle(sx + 1, sy + 8, 3.0f, color_rgba(196, 202, 228, ca));
        r_circle(sx + 12, sy + 8, 2.2f, color_rgba(196, 202, 228, ca));
        /* 月牙切割 */
        r_circle(sx - 8, sy - 6, 20, color_rgba(top.r, top.g, top.b, (uint8_t)(200 * night)));
    }

    /* 远山（两层视差，颜色随日夜+季节；加雪顶与阴影面） */
    Color farCol  = color_lerp(color_lerp(color_rgb(150, 130, 170), color_rgb(30, 34, 70), night),
                               sp.accent, 0.30f);
    Color midCol  = color_lerp(color_lerp(color_rgb(110, 96, 130),  color_rgb(22, 26, 56),  night),
                               sp.accent, 0.45f);
    Color snowCol = color_lerp(color_rgb(250, 250, 255), color_rgb(150, 160, 200), night);
    Color shadeCol = color_lerp(color_lerp(color_rgb(96, 80, 120), color_rgb(14, 16, 40), night),
                                sp.accent, 0.35f);

    /* 最远沙丘（雾感）先画，再叠两层山 */
    draw_dunes(w, night, &sp);

    float period = 420.f;
    for (int i = -1; i < 5; i++) {
        float bx = fmodf(-w->scrollFar, period) + i * period;
        float peakX = bx + period * 0.5f;
        float peakY = GROUND_Y - 190.f - 40.f * sinf(i * 2.3f);
        float pts[8];
        pts[0] = bx;            pts[1] = GROUND_Y;
        pts[2] = peakX;         pts[3] = peakY;
        pts[4] = bx + period;   pts[5] = GROUND_Y;
        r_poly(pts, 3, color_alpha(farCol, 0.75f));
        /* 右半阴影面（立体感） */
        float sh[6] = {
            peakX, peakY,
            bx + period, GROUND_Y,
            bx + period * 0.62f, GROUND_Y
        };
        r_poly(sh, 3, color_alpha(shadeCol, 0.30f));
        /* 雪顶 */
        float sn[6] = {
            peakX, peakY,
            peakX - 30.f, peakY + 40.f,
            peakX + 30.f, peakY + 40.f
        };
        r_poly(sn, 3, color_alpha(snowCol, 0.8f));
    }
    for (int i = -1; i < 6; i++) {
        float bx = fmodf(-w->scrollMid, 300.f) + i * 300.f;
        float peakX = bx + 150.f;
        float peakY = GROUND_Y - 110.f - 30.f * sinf(i * 3.7f);
        float pts[8];
        pts[0] = bx;              pts[1] = GROUND_Y;
        pts[2] = peakX;           pts[3] = peakY;
        pts[4] = bx + 300.f;      pts[5] = GROUND_Y;
        r_poly(pts, 3, color_alpha(midCol, 0.85f));
        /* 右半阴影面 */
        float sh[6] = {
            peakX, peakY,
            bx + 300.f, GROUND_Y,
            bx + 190.f, GROUND_Y
        };
        r_poly(sh, 3, color_alpha(shadeCol, 0.35f));
    }

    /* 中景灌叢（山脚剪影，色調隨季節：春嫩綠、秋楓紅、冬灰藍） */
    Color bushCol = color_lerp(color_lerp(color_rgb(74, 112, 72), color_rgb(18, 28, 44), night),
                               sp.bush, 0.60f);
    for (int i = 0; i < 9; i++) {
        float rx = fmodf(hash1(i * 17 + 2) * 1440.f - w->scrollMid, 1440.f);
        if (rx < 0) rx += 1440.f;
        float bx2 = rx - 80.f;
        float bw = 24.f + hash1(i * 23 + 9) * 30.f;
        r_ellipse(bx2, GROUND_Y + 2, bw, bw * 0.42f, color_alpha(bushCol, 0.8f));
        r_ellipse(bx2 + bw * 0.7f, GROUND_Y + 2, bw * 0.6f, bw * 0.3f,
                  color_alpha(bushCol, 0.7f));
    }

    /* 白雲（山前 drifting） */
    draw_clouds(w, night);

    /* 地平线雾带（大气透视） */
    r_rect_grad(0, GROUND_Y - 80.f, SCREEN_W, 80.f,
                color_alpha(bot, 0.f), color_alpha(bot, 0.5f));

    /* 地面（季節調色盤 + 夜間加深） */
    r_rect_grad(0, GROUND_Y, SCREEN_W, SCREEN_H - GROUND_Y,
                color_lerp(sp.groundTop, color_rgb(70, 62, 82), night),
                color_lerp(sp.groundBot, color_rgb(48, 44, 64),  night));
    r_rect(0, GROUND_Y, SCREEN_W, 3,
           color_lerp(sp.groundLine, color_rgb(110, 100, 130), night));

    /* 地面滚动纹理：碎石块 + 短横线 */
    Color stoneCol = color_lerp(sp.stone, color_rgb(56, 50, 72), night);
    for (int i = 0; i < 14; i++) {
        float rx = fmodf(hash1(i * 31 + 7) * 1500.f - w->scrollGround, 1500.f);
        if (rx < 0) rx += 1500.f;
        float dx = rx - 110.f;
        float dy = GROUND_Y + 12.f + hash1(i * 41 + 3) * 78.f;
        float sr = 2.5f + hash1(i * 13 + 1) * 4.f;
        r_ellipse(dx, dy, sr * 1.5f, sr * 0.75f, stoneCol);
    }
    Color dashCol = color_lerp(sp.dash, color_rgb(60, 54, 76), night);
    for (int i = 0; i < 20; i++) {
        float dx = fmodf((float)i * 173.f - w->scrollGround * (0.8f + 0.4f * ((i * 37 % 10) / 10.f)),
                         SCREEN_W + 100.f) - 50.f;
        float dy = GROUND_Y + 14.f + (float)((i * 53) % 70);
        r_rect(dx, dy, 18.f + (float)((i * 29) % 30), 2.5f, dashCol);
    }
}

Color world_ambient_tint(World* w, Color base)
{
    float night = night_amount(w->cycleT);
    /* 夜間物體染色與季節融合（冬季冷紫藍、秋季暖橙紅、夏季深藍） */
    SeasonPalette sp = season_palette(season_phase(w->seasonM));
    Color nightCol = color_lerp(color_rgb(base.r / 3, base.g / 3, base.b / 2 + 20),
                                sp.nightTint, 0.35f);
    return color_lerp(base, nightCol, night * 0.45f);
}