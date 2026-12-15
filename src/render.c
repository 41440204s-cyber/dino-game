/* render.c — 純 C 軟體渲染器實作
 *
 * 幀緩衝格式：uint32 緊密排列，Little-Endian 記憶體佈局 B,G,R,A，
 * 數值層面視為 0xAARRGGBB，與 32bpp DIB 相容。
 */
#include "render.h"
#include <string.h>
#include <math.h>
#include <stdlib.h>   /* malloc / free（渲染緩衝區配置） */

static float clampf_local2(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* ===== 內部狀態 ===== */
static HWND      g_hwnd    = NULL;
static int       g_w       = SCREEN_W;
static int       g_h       = SCREEN_H;
static int       g_fbW     = SCREEN_W * RENDER_SS;
static int       g_fbH     = SCREEN_H * RENDER_SS;
static uint32_t* g_fb      = NULL;   /* 超取樣幀緩衝 */
static HDC       g_memDC   = NULL;   /* 1x 雙緩衝 */
static HBITMAP   g_memBmp  = NULL;
static void*     g_memBits = NULL;
static float     g_shakeX  = 0.f, g_shakeY = 0.f;

#define MAX_FONTS 8
static HFONT g_fonts[MAX_FONTS];
static int   g_fontSizes[MAX_FONTS];
static int   g_fontCount = 0;

/* ===== 色彩工具 ===== */
static float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

Color color_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    Color c = { r, g, b, 255 };
    return c;
}

Color color_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    Color c = { r, g, b, a };
    return c;
}

Color color_lerp(Color a, Color b, float t)
{
    t = clamp01(t);
    Color c;
    c.r = (uint8_t)(a.r + (b.r - a.r) * t + 0.5f);
    c.g = (uint8_t)(a.g + (b.g - a.g) * t + 0.5f);
    c.b = (uint8_t)(a.b + (b.b - a.b) * t + 0.5f);
    c.a = (uint8_t)(a.a + (b.a - a.a) * t + 0.5f);
    return c;
}

Color color_alpha(Color c, float a)
{
    c.a = (uint8_t)(clamp01(a) * 255.f + 0.5f);
    return c;
}

/* ===== 像素基底設施 ===== */
static inline uint32_t pack(Color c)
{
    return (uint32_t)c.r | ((uint32_t)c.g << 8) |
           ((uint32_t)c.b << 16) | ((uint32_t)c.a << 24);
}

/* alpha 混合（dst 視為已含不透明背景） */
static inline uint32_t blend_px(uint32_t dst, uint32_t src)
{
    uint32_t sa = src >> 24;
    if (sa == 255u) return src;
    if (sa == 0u)   return dst;
    uint32_t inv = 255u - sa;
    uint32_t r = ((src & 0xFFu) * sa + (dst & 0xFFu) * inv) / 255u;
    uint32_t g = (((src >> 8) & 0xFFu) * sa + ((dst >> 8) & 0xFFu) * inv) / 255u;
    uint32_t b = (((src >> 16) & 0xFFu) * sa + ((dst >> 16) & 0xFFu) * inv) / 255u;
    return r | (g << 8) | (b << 16) | 0xFF000000u;
}

/* 水平區間填充（含裁剪） */
static void span(int x0, int x1, int y, uint32_t p)
{
    if (y < 0 || y >= g_fbH) return;
    if (x0 < 0) x0 = 0;
    if (x1 > g_fbW) x1 = g_fbW;
    if (x0 >= x1) return;
    uint32_t* row = g_fb + (size_t)y * g_fbW;
    if ((p >> 24) == 255u) {
        for (int i = x0; i < x1; i++) row[i] = p;
    } else {
        for (int i = x0; i < x1; i++) row[i] = blend_px(row[i], p);
    }
}

/* 邏輯座標 → 超取樣像素座標（含震動偏移） */
static inline float fx(float x) { return (x + g_shakeX) * RENDER_SS; }
static inline float fy(float y) { return (y + g_shakeY) * RENDER_SS; }
static inline int floor_i(float v) { return (int)(v >= 0 ? (int)v : (int)v - 1); }
static inline int ceil_i(float v)  { int t = (int)v; return ((float)t > v) ? t + 1 : t; }

/* ===== 繪製原語 ===== */
void r_rect(float x, float y, float w, float h, Color c)
{
    if (c.a == 0 || w <= 0 || h <= 0) return;
    int x0 = floor_i(fx(x)), x1 = ceil_i(fx(x + w));
    int y0 = floor_i(fy(y)), y1 = ceil_i(fy(y + h));
    uint32_t p = pack(c);
    for (int yy = y0; yy < y1; yy++) span(x0, x1, yy, p);
}

void r_rect_grad(float x, float y, float w, float h, Color top, Color bottom)
{
    if (top.a == 0 && bottom.a == 0) return;
    int x0 = floor_i(fx(x)), x1 = ceil_i(fx(x + w));
    int y0 = floor_i(fy(y)), y1 = ceil_i(fy(y + h));
    int rows = y1 - y0;
    if (rows <= 0) return;
    for (int yy = y0; yy < y1; yy++) {
        float t = rows > 1 ? (float)(yy - y0) / (float)(rows - 1) : 0.f;
        span(x0, x1, yy, pack(color_lerp(top, bottom, t)));
    }
}

void r_ellipse_grad(float cx, float cy, float rx, float ry, Color top, Color bottom)
{
    if (rx <= 0 || ry <= 0) return;
    int y0 = floor_i(fy(cy - ry)), y1 = ceil_i(fy(cy + ry));
    for (int yy = y0; yy < y1; yy++) {
        float ly = ((float)yy + 0.5f) / RENDER_SS - g_shakeY;
        float dy = (ly - cy) / ry;
        if (dy <= -1.f || dy >= 1.f) continue;
        float hw = rx * sqrtf(1.f - dy * dy);
        int x0 = floor_i(fx(cx - hw)), x1 = ceil_i(fx(cx + hw));
        float t = (dy + 1.f) * 0.5f;
        span(x0, x1, yy, pack(color_lerp(top, bottom, t)));
    }
}

void r_ellipse(float cx, float cy, float rx, float ry, Color c)
{
    r_ellipse_grad(cx, cy, rx, ry, c, c);
}

void r_circle(float cx, float cy, float r, Color c)
{
    r_ellipse(cx, cy, r, r, c);
}

void r_round_rect(float x, float y, float w, float h, float radius, Color c)
{
    if (c.a == 0 || w <= 0 || h <= 0) return;
    float rad = clampf_local2(radius, 0.f, (w < h ? w : h) * 0.5f);
    if (rad < 0.5f) { r_rect(x, y, w, h, c); return; }
    int y0 = floor_i(fy(y)), y1 = ceil_i(fy(y + h));
    uint32_t p = pack(c);
    for (int yy = y0; yy < y1; yy++) {
        float ly = ((float)yy + 0.5f) / RENDER_SS - g_shakeY;
        float inset = 0.f;
        if (ly < y + rad) {
            float d = (y + rad) - ly;
            inset = rad - sqrtf(rad * rad - d * d);
        } else if (ly > y + h - rad) {
            float d = ly - (y + h - rad);
            inset = rad - sqrtf(rad * rad - d * d);
        }
        span(floor_i(fx(x + inset)), ceil_i(fx(x + w - inset)), yy, p);
    }
}

/* 多邊形掃描線填充（偶數-奇數規則） */
#define MAX_POLY_PTS 256
void r_poly(const float* pts, int count, Color c)
{
    if (count < 3 || c.a == 0) return;
    if (count > MAX_POLY_PTS) count = MAX_POLY_PTS;

    float px[MAX_POLY_PTS], py[MAX_POLY_PTS];
    float ymin = 1e30f, ymax = -1e30f;
    for (int i = 0; i < count; i++) {
        px[i] = fx(pts[2 * i]);
        py[i] = fy(pts[2 * i + 1]);
        if (py[i] < ymin) ymin = py[i];
        if (py[i] > ymax) ymax = py[i];
    }
    uint32_t p = pack(c);
    int yStart = floor_i(ymin), yEnd = ceil_i(ymax);
    float xs[MAX_POLY_PTS];

    for (int yy = yStart; yy < yEnd; yy++) {
        float yc = (float)yy + 0.5f;
        int n = 0;
        for (int i = 0, j = count - 1; i < count; j = i++) {
            float yi = py[i], yj = py[j];
            if ((yi <= yc && yj > yc) || (yj <= yc && yi > yc)) {
                float t = (yc - yi) / (yj - yi);
                xs[n++] = px[i] + t * (px[j] - px[i]);
            }
        }
        if (n < 2) continue;
        /* 插入排序 */
        for (int i = 1; i < n; i++) {
            float key = xs[i];
            int j = i - 1;
            while (j >= 0 && xs[j] > key) { xs[j + 1] = xs[j]; j--; }
            xs[j + 1] = key;
        }
        for (int i = 0; i + 1 < n; i += 2)
            span(floor_i(xs[i]), ceil_i(xs[i + 1]), yy, p);
    }
}

/* 圓端粗線段（capsule） */
void r_capsule(float x1, float y1, float x2, float y2, float w, Color c)
{
    float r = w * 0.5f;
    float dx = x2 - x1, dy = y2 - y1;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) { r_circle(x1, y1, r, c); return; }
    float nx = -dy / len * r, ny = dx / len * r;
    float quad[8] = {
        x1 + nx, y1 + ny,
        x2 + nx, y2 + ny,
        x2 - nx, y2 - ny,
        x1 - nx, y1 - ny
    };
    r_poly(quad, 4, c);
    r_circle(x1, y1, r, c);
    r_circle(x2, y2, r, c);
}

void r_line(float x1, float y1, float x2, float y2, float w, Color c)
{
    r_capsule(x1, y1, x2, y2, w, c);
}

/* 三次貝塞爾曲線展平（等參數取樣） */
int r_bezier_cubic(float* out, int maxPts,
                   float x0, float y0, float x1, float y1,
                   float x2, float y2, float x3, float y3)
{
    int seg = 16;
    if (maxPts < seg + 1) seg = maxPts - 1;
    if (seg < 1) return 0;
    for (int i = 0; i <= seg; i++) {
        float t = (float)i / (float)seg;
        float u = 1.f - t;
        float b0 = u * u * u, b1 = 3.f * u * u * t,
              b2 = 3.f * u * t * t, b3 = t * t * t;
        out[2 * i]     = b0 * x0 + b1 * x1 + b2 * x2 + b3 * x3;
        out[2 * i + 1] = b0 * y0 + b1 * y1 + b2 * y2 + b3 * y3;
    }
    return seg + 1;
}

/* ===== 生命週期 ===== */
HWND render_hwnd(void) { return g_hwnd; }

bool render_init(HWND hwnd, int width, int height)
{
    g_hwnd = hwnd;
    g_w = width; g_h = height;
    g_fbW = width * RENDER_SS;
    g_fbH = height * RENDER_SS;
    g_fb = (uint32_t*)malloc((size_t)g_fbW * g_fbH * sizeof(uint32_t));
    if (!g_fb) return false;

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = width;
    bi.bmiHeader.biHeight = -height;   /* top-down，與幀緩衝列序一致 */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    g_memDC = CreateCompatibleDC(NULL);
    if (!g_memDC) { free(g_fb); g_fb = NULL; return false; }
    g_memBmp = CreateDIBSection(g_memDC, &bi, DIB_RGB_COLORS, &g_memBits, NULL, 0);
    if (!g_memBmp) { DeleteDC(g_memDC); g_memDC = NULL; free(g_fb); g_fb = NULL; return false; }
    SelectObject(g_memDC, g_memBmp);
    return true;
}

void render_shutdown(void)
{
    for (int i = 0; i < g_fontCount; i++) DeleteObject(g_fonts[i]);
    g_fontCount = 0;
    if (g_memBmp) DeleteObject(g_memBmp);
    if (g_memDC) DeleteDC(g_memDC);
    free(g_fb);
    g_fb = NULL; g_memBmp = NULL; g_memDC = NULL; g_memBits = NULL;
}

void render_begin(float shakeX, float shakeY)
{
    g_shakeX = shakeX;
    g_shakeY = shakeY;
    uint32_t clear = 0xFF000000u;   /* 不透明黑（世界層會覆蓋全畫面） */
    size_t total = (size_t)g_fbW * g_fbH;
    for (size_t i = 0; i < total; i++) g_fb[i] = clear;
}

void render_end(void)
{
    /* 盒式下採樣：SS x SS 區塊平均 → 1x 雙緩衝 */
    uint32_t* out = (uint32_t*)g_memBits;
    const int n = RENDER_SS * RENDER_SS;
    for (int y = 0; y < g_h; y++) {
        uint32_t* orow = out + (size_t)y * g_w;
        const uint32_t* frow = g_fb + (size_t)y * RENDER_SS * g_fbW;
        for (int x = 0; x < g_w; x++) {
            uint32_t sr = 0, sg = 0, sb = 0;
            for (int sy = 0; sy < RENDER_SS; sy++) {
                const uint32_t* f2 = frow + (size_t)sy * g_fbW + x * RENDER_SS;
                for (int sx = 0; sx < RENDER_SS; sx++) {
                    uint32_t p = f2[sx];
                    sr += p & 0xFFu;
                    sg += (p >> 8) & 0xFFu;
                    sb += (p >> 16) & 0xFFu;
                }
            }
            orow[x] = (sr / n) | ((sg / n) << 8) | ((sb / n) << 16) | 0xFF000000u;
        }
    }
    HDC wnd = GetDC(g_hwnd);
    if (wnd) {
        BitBlt(wnd, 0, 0, g_w, g_h, g_memDC, 0, 0, SRCCOPY);
        ReleaseDC(g_hwnd, wnd);
    }
}

/* ===== 文字（GDI TrueType，最上層原生解析度繪製） ===== */
static HFONT get_font(int pt)
{
    for (int i = 0; i < g_fontCount; i++)
        if (g_fontSizes[i] == pt) return g_fonts[i];
    if (g_fontCount >= MAX_FONTS) return g_fonts[0];
    g_fonts[g_fontCount] = CreateFontW(-pt, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    g_fontSizes[g_fontCount] = pt;
    return g_fonts[g_fontCount++];
}

static void draw_text(float x, float y, const char* text, Color c,
                      int sizePt, int align, Color shadow)
{
    HDC wnd = GetDC(g_hwnd);
    if (!wnd) return;
    HFONT old = (HFONT)SelectObject(wnd, get_font(sizePt));
    SetBkMode(wnd, TRANSPARENT);

    /* 量測文字寬度以支援置中/置右 */
    SIZE sz;
    wchar_t wbuf[256];
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, wbuf, 256);
    if (n > 0) GetTextExtentPoint32W(wnd, wbuf, n - 1, &sz);
    else sz.cx = 0;

    float dx = align == 1 ? x - sz.cx * 0.5f : (align == 2 ? x - (float)sz.cx : x);

    if (shadow.a) {
        SetTextColor(wnd, RGB(shadow.r, shadow.g, shadow.b));
        TextOutA(wnd, (int)dx + 2, (int)y + 2, text, lstrlenA(text));
    }
    SetTextColor(wnd, RGB(c.r, c.g, c.b));
    TextOutA(wnd, (int)dx, (int)y, text, lstrlenA(text));

    SelectObject(wnd, old);
    ReleaseDC(g_hwnd, wnd);
}

void r_text(float x, float y, const char* text, Color c, int sizePt, int align)
{
    draw_text(x, y, text, c, sizePt, align, color_rgba(0, 0, 0, 0));
}

void r_text_shadow(float x, float y, const char* text, Color c, Color shadow,
                   int sizePt, int align)
{
    draw_text(x, y, text, c, sizePt, align, shadow);
}
