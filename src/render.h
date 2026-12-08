/* render.h — 純 C 軟體渲染器（美術層核心）
 *
 * 管線：
 *   場景以邏輯座標 (1280x720) 繪入 2x 超取樣幀緩衝 (2560x1440)
 *   → 盒式下採樣抗鋸齒至 1280x720
 *   → BitBlt 雙緩衝貼回視窗
 *   → 文字以 GDI TrueType 繪於最上層（原生解析度、自動抗鋸齒）
 *
 * 所有繪製原語皆支援 alpha 混合；不透明填充分快速路徑。
 */
#ifndef RENDER_H
#define RENDER_H

#include <windows.h>
#include <stdint.h>
#include <stdbool.h>

#define SCREEN_W      1280
#define SCREEN_H      720
#define RENDER_SS     2       /* 超取樣倍率（高解析渲染） */

/* RGBA 色彩（a: 0 全透明 .. 255 全不透明） */
typedef struct {
    uint8_t r, g, b, a;
} Color;

Color color_rgb(uint8_t r, uint8_t g, uint8_t b);
Color color_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
Color color_lerp(Color a, Color b, float t);
Color color_alpha(Color c, float a);      /* 設定 alpha 後返回 */

/* ===== 生命週期 ===== */
bool render_init(HWND hwnd, int width, int height);
void render_shutdown(void);
HWND render_hwnd(void);

/* ===== 幀開始/結束 =====
 * shakeX/shakeY：畫面震動偏移（邏輯像素） */
void render_begin(float shakeX, float shakeY);
void render_end(void);

/* ===== 繪製原語（邏輯座標） ===== */
void r_rect(float x, float y, float w, float h, Color c);
void r_rect_grad(float x, float y, float w, float h, Color top, Color bottom);
void r_ellipse(float cx, float cy, float rx, float ry, Color c);
void r_ellipse_grad(float cx, float cy, float rx, float ry, Color top, Color bottom);
void r_circle(float cx, float cy, float r, Color c);
void r_round_rect(float x, float y, float w, float h, float radius, Color c);

/* 多邊形填充（頂點陣列 xyxy...，偶數-奇數規則；呼叫端負責貝塞爾展平） */
void r_poly(const float* pts, int count, Color c);

/* 粗線段（圓端capsule）與細線 */
void r_capsule(float x1, float y1, float x2, float y2, float w, Color c);
void r_line(float x1, float y1, float x2, float y2, float w, Color c);

/* 三次貝塞爾曲線展平為多邊形頂點；回傳寫入的點數（out 容量 >= maxPts*2） */
int r_bezier_cubic(float* out, int maxPts,
                   float x0, float y0, float x1, float y1,
                   float x2, float y2, float x3, float y3);

/* ===== 文字（GDI TrueType，於 render_end 後繪製於最上層） =====
 * align: 0 置左 / 1 置中 / 2 置右（以 x 為錨點） */
void r_text(float x, float y, const char* text, Color c, int sizePt, int align);
void r_text_shadow(float x, float y, const char* text, Color c, Color shadow,
                   int sizePt, int align);

#endif /* RENDER_H */
