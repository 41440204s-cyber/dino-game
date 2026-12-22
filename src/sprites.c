/* sprites.c — 程序化向量美术（分区块绘制） */
#include "sprites.h"
#include <math.h>
#include <string.h>

/* =========================================================
 *  粒子系统
 * ========================================================= */
void particles_init(Particles* p) { memset(p, 0, sizeof(*p)); }

static Particle* p_find(Particles* p)
{
    for (int i = 0; i < MAX_PARTICLES; i++)
        if (!p->list[i].active) return &p->list[i];
    return NULL;
}

void particles_burst(Particles* p, FxEvent ev, float x, float y)
{
    int n;
    switch (ev) {
    case FXP_DUST: n = 3; break;
    case FXP_LAND: n = 8; break;
    case FXP_CRACK: n = 14; break;
    case FXP_CONFETTI: n = 26; break;
    case FXP_SPARK: n = 12; break;
    case FXP_FEVER: n = 18; break;
    case FXP_SMASH: n = 16; break;
    case FXP_FIRE_BALL: n = 8; break;
    case FXP_FIRE_EXPLODE: n = 20; break;
    default: n = 6; break;
    }
    for (int i = 0; i < n; i++) {
        Particle* pt = p_find(p);
        if (!pt) return;
        pt->active = true;
        pt->life = pt->maxLife = randf(0.35f, 0.9f);
        pt->gravity = true;
        pt->col = color_rgb(200, 200, 200);
        pt->size = randf(2.f, 5.f);

        switch (ev) {
        case FXP_DUST:
            pt->x = x + randf(-6, 6); pt->y = y;
            pt->vx = randf(-90, -30); pt->vy = randf(-60, -10);
            pt->col = color_rgba(190, 160, 120, 200);
            pt->size = randf(2.5f, 6.f);
            pt->gravity = false;
            break;
        case FXP_LAND:
            pt->x = x + randf(-10, 10); pt->y = y;
            pt->vx = randf(-140, 140); pt->vy = randf(-120, -20);
            pt->col = color_rgba(200, 170, 130, 220);
            break;
        case FXP_CRACK:
            pt->x = x; pt->y = y;
            pt->vx = randf(-180, 180); pt->vy = randf(-260, -40);
            pt->col = color_rgba(250, 245, 230, 255);
            pt->size = randf(3.f, 7.f);
            break;
        case FXP_CONFETTI: {
            static const Color CC[] = {
                {255,90,90,255},{255,200,60,255},{90,200,255,255},{160,255,120,255},{230,120,255,255}
            };
            pt->x = x; pt->y = y;
            pt->vx = randf(-220, 220); pt->vy = randf(-330, -80);
            pt->col = CC[randi(0, 4)];
            pt->size = randf(3.f, 6.5f);
            break;
        }
        case FXP_SPARK:
            pt->x = x; pt->y = y;
            pt->vx = randf(-160, 160); pt->vy = randf(-160, 160);
            pt->col = color_rgba(120, 220, 255, 255);
            pt->gravity = false;
            pt->size = randf(1.5f, 3.5f);
            break;
        case FXP_FEVER:
            pt->x = x + randf(-20, 20); pt->y = y + randf(-30, 30);
            pt->vx = randf(-60, 60); pt->vy = randf(-120, -30);
            pt->col = color_rgba(255, 140 + (uint8_t)randi(0, 80), 40, 230);
            pt->size = randf(3.f, 8.f);
            break;
        case FXP_SMASH:
            pt->x = x; pt->y = y + randf(-20, 10);
            pt->vx = randf(-240, 60); pt->vy = randf(-280, -60);
            pt->col = color_rgba(90, 190, 90, 255);
            pt->size = randf(3.f, 8.f);
            break;
        case FXP_FIRE_BALL:
            pt->x = x; pt->y = y;
            pt->vx = randf(60, 240); pt->vy = randf(-70, 70);
            pt->col = color_rgba(255, (uint8_t)(140 + randi(0, 80)), 40, 240);
            pt->gravity = false;
            pt->size = randf(2.f, 5.f);
            break;
        case FXP_FIRE_EXPLODE:
            pt->x = x + randf(-8, 8); pt->y = y + randf(-8, 8);
            pt->vx = randf(-280, 280); pt->vy = randf(-280, 120);
            pt->col = color_rgba(255, (uint8_t)(110 + randi(0, 110)), 30, 255);
            pt->size = randf(3.f, 8.f);
            break;
        default: break;
        }
    }
}

void particles_update(Particles* p, float dt)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle* pt = &p->list[i];
        if (!pt->active) continue;
        pt->life -= dt;
        if (pt->life <= 0) { pt->active = false; continue; }
        if (pt->gravity) pt->vy += 900.f * dt;
        pt->x += pt->vx * dt;
        pt->y += pt->vy * dt;
    }
}

void particles_draw(const Particles* p)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle* pt = &p->list[i];
        if (!pt->active) continue;
        float a = pt->life / pt->maxLife;
        r_circle(pt->x, pt->y, pt->size * (0.5f + 0.5f * a),
                 color_alpha(pt->col, a));
    }
}

/* =========================================================
 *  恐龍（程序化向量：貝塞爾身体、奔跑腿部、蹲下/俯衝姿态、服飾）
 * ========================================================= */
static Color mixt(Color base, Color tint) { return tint.a ? color_lerp(base, tint, 0.35f) : base; }

/* 背脊小三角刺（沿身體上緣排列） */
static void draw_back_spikes(float cx, float cy, float rx, float ry,
                             float s, Color col)
{
    static const float DX[3] = { -0.62f, -0.15f, 0.32f };  /* 沿椭圆上缘的相对位置 */
    static const float HS[3] = { 0.85f, 1.0f, 0.75f };     /* 刺高比例 */
    for (int i = 0; i < 3; i++) {
        float dx = DX[i] * rx;
        float byy = cy - ry * sqrtf(1.f - DX[i] * DX[i] * 0.8f);
        float hgt = (6.5f + 2.f * HS[i]) * s;
        float pts[6] = {
            cx + dx - 3.6f * s, byy + 1.5f * s,
            cx + dx + 3.6f * s, byy + 1.5f * s,
            cx + dx - 1.2f * s, byy - hgt
        };
        r_poly(pts, 3, col);
    }
}

void draw_dino(const Dino* d, float t, Color tint)
{
    float s = d->scale;
    float x = d->x, y = d->y;
    float cf = d->crouching ? 1.f : 0.f;   /* 蹲下姿态插值因子 */

    /* 阴影（蹲下更宽） */
    float airH = GROUND_Y - y;
    float shScale = clampf(1.f - airH / 500.f, 0.35f, 1.f);
    r_ellipse(x, GROUND_Y + 6, 30 * s * shScale * (1.f + 0.3f * cf), 6 * shScale,
              color_rgba(40, 30, 20, (uint8_t)(90 * shScale)));

    Color body  = mixt(color_rgb(86, 170, 88), tint);
    Color dark  = mixt(color_rgb(52, 128, 66), tint);
    Color belly = mixt(color_rgb(198, 232, 168), tint);
    Color spike = mixt(color_rgb(38, 100, 54), tint);
    /* 噴火龍型態：紅橘配色 */
    if (d->fireTimer > 0) {
        body  = mixt(color_rgb(226, 88, 44), tint);
        dark  = mixt(color_rgb(178, 52, 30), tint);
        belly = mixt(color_rgb(255, 190, 110), tint);
        spike = mixt(color_rgb(255, 150, 40), tint);
    }

    float bob = d->onGround ? sinf(d->runPhase * 2.f) * 1.5f * (1.f - 0.6f * cf) : 0.f;
    float by = y - bob;   /* 身体基准 y（脚底） */

    /* 姿态参数：蹲下时整体压低、前倾 */
    float bodyCY = by - (30.f - 13.f * cf) * s;   /* 身体中心 */
    float bodyRX = (19.f + 3.5f * cf) * s;
    float bodyRY = (17.f - 5.f * cf) * s;

    /* --- 尾巴（三段渐细 capsule，蹲下更水平贴地） --- */
    float wag = sinf(d->runPhase) * 4.f * (1.f - 0.4f * cf);
    float t1x = x - 8 * s,  t1y = bodyCY + 2 * s;
    float t2x = x - (26.f + 6.f * cf) * s, t2y = t1y + (6.f - 2.f * cf) * s + wag * 0.4f;
    float t3x = x - (40.f + 10.f * cf) * s, t3y = t2y + (8.f - 4.f * cf) * s + wag;
    r_capsule(t1x, t1y, t2x, t2y, 15 * s, body);
    r_capsule(t2x, t2y, t3x, t3y, 9 * s, dark);
    /* 尾尖浅色环 */
    r_capsule(t3x, t3y, t3x - 5 * s, t3y + 2 * s, 5 * s, belly);

    /* --- 腿（奔跑循环 / 蹲下矮步 / 空中收腿） --- */
    float legA, legB, hipY, legW;
    if (d->onGround) {
        float amp = 10.f * (1.f - 0.45f * cf);   /* 蹲下步幅变小 */
        legA = sinf(d->runPhase) * amp;
        legB = sinf(d->runPhase + 3.14159f) * amp;
        hipY = by - (22.f - 12.f * cf) * s;
        legW = (8.f + 1.5f * cf) * s;
    } else if (d->diving) {
        legA = 8.f; legB = 12.f;
        hipY = by - 22 * s; legW = 8 * s;
    } else {
        legA = -6.f; legB = -10.f;   /* 跳跃收腿 */
        hipY = by - 22 * s; legW = 8 * s;
    }
    Color legCol = (d->springTimer > 0)
                 ? mixt(color_rgb(255, 140, 40), tint)   /* 弹簧鞋橙色 */
                 : dark;
    float footSpread = (1.f + 0.5f * cf) * s;
    /* 后腿（蹲下时后撤） */
    float bfx = x - 6 * s * footSpread + legB * 0.6f * s;
    r_capsule(x - 6 * s * footSpread, hipY, bfx, by - 2 * s, legW, legCol);
    r_ellipse(bfx + 3 * s, by - 1 * s, 7 * s, 3.5f * s, legCol);
    /* 前腿（蹲下时前探） */
    float ffx = x + 6 * s * footSpread + legA * 0.6f * s;
    r_capsule(x + 6 * s * footSpread, hipY, ffx, by - 2 * s, legW, legCol);
    r_ellipse(ffx + 3 * s, by - 1 * s, 7 * s, 3.5f * s, legCol);
    /* 脚趾白爪 */
    Color claw = color_rgb(240, 244, 230);
    r_circle(bfx + 8.5f * s, by - 1.5f * s, 1.3f * s, claw);
    r_circle(ffx + 8.5f * s, by - 1.5f * s, 1.3f * s, claw);
    /* 弹簧鞋 coil */
    if (d->springTimer > 0) {
        for (int i = 0; i < 3; i++) {
            float cy2 = by - 4 * s - i * 3.2f * s;
            r_capsule(x - 10 * s, cy2, x + 12 * s, cy2, 1.6f * s,
                      color_rgb(255, 220, 120));
        }
    }

    /* --- 身体 --- */
    r_ellipse(x, bodyCY, bodyRX, bodyRY, body);
    r_ellipse(x + 3 * s, bodyCY + 4 * s, 11 * s, (10.f - 2.5f * cf) * s, belly);
    /* 背脊刺 */
    draw_back_spikes(x - 1 * s, bodyCY, bodyRX, bodyRY, s, spike);

    /* --- 脖子与头（蹲下时头前倾压低） --- */
    float headY = bodyCY - (16.f - 7.f * cf) * s + (d->diving ? 6 * s : 0.f);
    float headX = x + (13.f + 8.f * cf) * s;
    r_capsule(x + 6 * s, bodyCY - 6 * s, headX - 2 * s, headY + 4 * s,
              (12.f - 1.5f * cf) * s, body);
    /* 头部 */
    r_ellipse(headX, headY, 12 * s, 9 * s, body);
    /* 口鼻部 */
    r_round_rect(headX + 2 * s, headY - 3 * s, 14 * s, 8 * s, 3 * s, body);
    /* 嘴线 */
    r_capsule(headX + 4 * s, headY + 2.5f * s, headX + 15 * s, headY + 2.5f * s,
              1.2f * s, dark);
    /* 小牙（两颗，口鼻下缘） */
    Color tooth = color_rgb(245, 248, 235);
    float tpts[6];
    tpts[0] = headX + 6 * s;  tpts[1] = headY + 2.5f * s;
    tpts[2] = headX + 8.4f * s; tpts[3] = headY + 2.5f * s;
    tpts[4] = headX + 7.2f * s; tpts[5] = headY + 5.2f * s;
    r_poly(tpts, 3, tooth);
    tpts[0] = headX + 10.4f * s; tpts[1] = headY + 2.5f * s;
    tpts[2] = headX + 12.8f * s; tpts[3] = headY + 2.5f * s;
    tpts[4] = headX + 11.6f * s; tpts[5] = headY + 5.0f * s;
    r_poly(tpts, 3, tooth);
    /* 鼻孔 */
    r_circle(headX + 12 * s, headY - 1 * s, 1.1f * s, dark);
    /* 脸颊红晕 */
    r_circle(headX - 3 * s, headY + 2 * s, 2.4f * s, color_rgba(255, 140, 130, 80));

    /* --- 眼睛（含眨眼；蹲下时眼神更专注：眉毛下压） --- */
    bool blink = d->blinkT < 0.f;
    if (d->costume == COSTUME_SUNGLASSES) {
        /* 墨鏡：横跨眼部的黑条 */
        r_round_rect(headX - 4 * s, headY - 5 * s, 14 * s, 6 * s, 2 * s,
                     color_rgb(20, 20, 26));
        r_capsule(headX - 4 * s, headY - 3 * s, headX - 11 * s, headY - 4 * s,
                  1.6f * s, color_rgb(20, 20, 26));
    } else if (blink) {
        r_capsule(headX + 1 * s, headY - 2.5f * s, headX + 6 * s, headY - 2.5f * s,
                  1.4f * s, dark);
    } else {
        r_circle(headX + 3.5f * s, headY - 2.5f * s, 3 * s, color_rgb(255, 255, 255));
        r_circle(headX + 4.5f * s, headY - 2.5f * s, 1.6f * s, color_rgb(20, 30, 20));
        /* 眉毛（蹲下时压低显锐利） */
        float browDrop = 1.2f * cf;
        r_capsule(headX + 0.5f * s, headY - 6.5f * s + browDrop * s,
                  headX + 6.5f * s, headY - 5.8f * s + browDrop * s,
                  1.4f * s, dark);
    }

    /* --- 小手 --- */
    float armSw = d->onGround ? sinf(d->runPhase + 1.f) * 3.f : -4.f;
    float armY = bodyCY - 1 * s;
    r_capsule(x + 4 * s, armY, x + 12 * s, armY + 6 * s + armSw * s, 4.5f * s, dark);

    /* --- 服饰 --- */
    switch (d->costume) {
    case COSTUME_PARTY_HAT: {
        float hx = headX - 2 * s, hy = headY - 8 * s;
        float pts[6] = { hx - 6 * s, hy, hx + 6 * s, hy, hx, hy - 16 * s };
        r_poly(pts, 3, color_rgb(240, 80, 120));
        r_circle(hx, hy - 16 * s, 3 * s, color_rgb(255, 220, 80));
        /* 彩带条纹 */
        r_capsule(hx - 3 * s, hy - 5 * s, hx + 3 * s, hy - 5 * s, 1.6f * s,
                  color_rgb(255, 255, 255));
        break;
    }
    case COSTUME_SCARF: {
        float ny = bodyCY - 8 * s;
        r_capsule(x + 2 * s, ny, x + 14 * s, ny - 2 * s, 5 * s,
                  color_rgb(220, 60, 60));
        /* 飘动巾尾 */
        float w1 = sinf(t * 9.f) * 5.f;
        float w2 = sinf(t * 9.f + 1.5f) * 6.f;
        r_capsule(x - 2 * s, ny, x - 14 * s, ny + 4 * s + w1, 4 * s,
                  color_rgb(220, 60, 60));
        r_capsule(x - 14 * s, ny + 4 * s + w1, x - 24 * s, ny + 10 * s + w2, 3.4f * s,
                  color_rgb(190, 45, 45));
        break;
    }
    case COSTUME_CROWN: {
        float cx0 = headX - 8 * s, cy0 = headY - 8 * s;
        /* 七点多边形皇冠（含底部收口） */
        float crown[14] = {
            cx0, cy0, cx0 + 16 * s, cy0,
            cx0 + 16 * s, cy0 - 6 * s, cx0 + 12 * s, cy0 - 1.5f * s,
            cx0 + 8 * s, cy0 - 9 * s, cx0 + 4 * s, cy0 - 1.5f * s,
            cx0, cy0 - 6 * s
        };
        r_poly(crown, 7, color_rgb(255, 200, 40));
        r_circle(cx0 + 8 * s, cy0 - 9 * s, 1.8f * s, color_rgb(255, 90, 90));
        break;
    }
    default: break;
    }

<<<<<<< HEAD
<<<<<<< HEAD
    /* --- 护盾光环（流动彩虹：环描边按相位生成循环 RGB） --- */
=======
    /* --- 噴火龍火炎冠與嘴部暖光 --- */
    if (d->fireTimer > 0) {
        for (int i = 0; i < 3; i++) {
            float fx = headX - 6 * s + i * 6 * s;
            float fh = (8.f + 3.f * sinf(t * 10.f + i * 2.1f)) * s;
            float fpts[6] = {
                fx - 3 * s, headY - 8 * s,
                fx + 3 * s, headY - 8 * s,
                fx, headY - 8 * s - fh
            };
            r_poly(fpts, 3, i == 1 ? color_rgb(255, 220, 80)
                                   : color_rgb(255, 120, 30));
        }
        r_circle(headX + 14 * s, headY + 2 * s,
                 4 * s + sinf(t * 12.f) * 1.5f,
                 color_rgba(255, 150, 40, 120));
    }

    /* --- 护盾光环 --- */
>>>>>>> origin/feat/fire-dino-powerup
    if (d->shield) {
=======
    /* --- 护盾光环 --- */
    if (d->shieldActive || d->shieldTimer > 0) {
>>>>>>> feat/shield-timer
        float rr = (34.f + 6.f * cf) * s + sinf(t * 6.f) * 2.5f;
        r_circle(x + 2 * s, bodyCY, rr, color_rgba(255, 255, 255, 40));
        /* 环描边 */
        int seg = 26;
        for (int i = 0; i < seg; i++) {
            float a0 = (float)i / seg * 6.28318f + t * 2.f;
            float a1 = (float)(i + 1) / seg * 6.28318f + t * 2.f;
            float ph = (float)i / seg * 12.56637f + t * 5.f;
            Color rc;
            rc.r = (uint8_t)(128.f + 127.f * sinf(ph));
            rc.g = (uint8_t)(128.f + 127.f * sinf(ph + 2.094f));
            rc.b = (uint8_t)(128.f + 127.f * sinf(ph + 4.189f));
            rc.a = 190;
            r_capsule(x + 2 * s + cosf(a0) * rr, bodyCY + sinf(a0) * rr,
                      x + 2 * s + cosf(a1) * rr, bodyCY + sinf(a1) * rr,
                      1.8f, rc);
        }
    }
}

/* =========================================================
 *  仙人掌 / 翼龍
 * ========================================================= */
static void draw_cactus_one(float cx, float baseY, float w, float h, Color body, Color dark)
{
    /* 主干 */
    r_round_rect(cx - w * 0.5f, baseY - h, w, h, w * 0.45f, body);
    /* 顶部高光 */
    r_round_rect(cx - w * 0.28f, baseY - h + 3, w * 0.22f, h - 8, w * 0.1f,
                 color_alpha(color_rgb(180, 240, 170), 0.5f));
    /* 侧枝（高度过半才有） */
    if (h > 40) {
        float ay = baseY - h * 0.55f;
        r_capsule(cx - w * 0.4f, ay, cx - w * 1.1f, ay - 2, w * 0.5f, body);
        r_capsule(cx - w * 1.1f, ay - 2, cx - w * 1.1f, ay - h * 0.3f, w * 0.5f, body);
        r_capsule(cx + w * 0.4f, ay - h * 0.12f, cx + w * 1.05f, ay - h * 0.14f,
                  w * 0.45f, body);
        r_capsule(cx + w * 1.05f, ay - h * 0.14f, cx + w * 1.05f, ay - h * 0.42f,
                  w * 0.45f, body);
    }
    /* 底部阴影 */
    r_capsule(cx - w * 0.5f, baseY - 1, cx + w * 0.5f, baseY - 1, 2, dark);
}

void draw_obstacle(const Obstacle* o, Color tint)
{
    if (o->smashed) {
        /* 碎裂动画：碎片飞散由粒子处理，此处画残余矮桩 */
        float a = 1.f - o->smashT / 0.6f;
        draw_cactus_one(o->x + o->w * 0.5f, o->y, o->w * 0.6f, o->h * 0.3f,
                        color_alpha(mixt(color_rgb(70, 150, 70), tint), a),
                        color_alpha(mixt(color_rgb(40, 100, 48), tint), a));
        return;
    }

    Color body = mixt(color_rgb(74, 156, 74), tint);
    Color dark = mixt(color_rgb(44, 106, 50), tint);

    if (o->type == OB_CACTUS_SMALL) {
        draw_cactus_one(o->x + o->w * 0.5f, o->y, o->w, o->h, body, dark);
    } else if (o->type == OB_CACTUS_GROUP) {
        float cw = 20.f;
        for (int i = 0; i < o->variant; i++) {
            float hh = o->h * (1.f - 0.12f * fabsf((float)i - o->variant * 0.5f + 0.25f));
            draw_cactus_one(o->x + cw * 0.5f + i * (cw + 6.f), o->y, cw, hh, body, dark);
        }
    } else if (o->type == OB_CACTUS_BIG) {
        for (int i = 0; i < 3; i++)
            draw_cactus_one(o->x + 12.f + i * 20.f, o->y,
                            18.f, o->h * (1.f - 0.15f * (float)abs(i - 1)), body, dark);
    } else { /* OB_PTEROSAU */
        float flap = sinf(o->wingPhase);
        Color pBody = mixt(color_rgb(150, 110, 190), tint);
        Color pDark = mixt(color_rgb(100, 70, 140), tint);
        float cx = o->x + o->w * 0.5f, cy = o->y - o->h * 0.5f;
        /* 翅膀（上下拍动） */
        float wy = cy - flap * 14.f;
        float wl[6] = { cx - 4, cy, cx - 30, wy, cx - 10, cy + 6 };
        float wr[6] = { cx + 4, cy, cx + 30, wy, cx + 10, cy + 6 };
        r_poly(wl, 3, pDark);
        r_poly(wr, 3, pDark);
        /* 身体 */
        r_ellipse(cx, cy, 16, 9, pBody);
        /* 头＋喙 */
        r_ellipse(cx + 14, cy - 4, 7, 5, pBody);
        float beak[6] = { cx + 19, cy - 6, cx + 32, cy - 3, cx + 19, cy - 1 };
        r_poly(beak, 3, color_rgb(240, 170, 60));
        /* 眼 */
        r_circle(cx + 15, cy - 5, 1.6f, color_rgb(25, 20, 35));
        /* 尾 */
        float tail[6] = { cx - 14, cy - 2, cx - 24, cy - 6, cx - 14, cy + 3 };
        r_poly(tail, 3, pBody);
    }
}

/* =========================================================
 *  道具（彈簧鞋 / 護盾 / 彈簧墊 / 噴火龍）
 * ========================================================= */
void draw_powerup(const Powerup* p, float t)
{
    Rect r = powerup_rect(p);
    float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;

    if (p->used) {
        /* 踩下动画：弹簧垫压缩消失 */
        float a = 1.f - p->useT / 0.5f;
        r_rect(r.x, r.y + r.h * (1.f - a), r.w, r.h * a,
               color_rgba(255, 170, 40, (uint8_t)(200 * a)));
        return;
    }

    switch (p->type) {
    case PU_SPRING_SHOES: {
        /* 光晕＋弹簧图标 */
        r_circle(cx, cy, 24 + sinf(t * 5.f) * 2, color_rgba(255, 180, 60, 60));
        /* 弹簧圈 */
        for (int i = 0; i < 4; i++) {
            float yy = cy + 10 - i * 6.5f;
            r_capsule(cx - 9, yy, cx + 9, yy - 2.5f, 2.6f,
                      color_rgb(255, 170, 50));
        }
        /* 顶板与底板 */
        r_round_rect(cx - 11, cy - 18, 22, 4.5f, 2, color_rgb(255, 210, 90));
        r_round_rect(cx - 11, cy + 13, 22, 4.5f, 2, color_rgb(255, 210, 90));
        break;
    }
    case PU_SHIELD: {
        r_circle(cx, cy, 22 + sinf(t * 5.f) * 2, color_rgba(90, 200, 255, 60));
        /* 盾形 */
        float pts[16] = {
            cx, cy - 15, cx + 12, cy - 9, cx + 12, cy + 2,
            cx + 8, cy + 10, cx, cy + 16, cx - 8, cy + 10,
            cx - 12, cy + 2, cx - 12, cy - 9
        };
        r_poly(pts, 8, color_rgba(70, 180, 250, 230));
        float inner[8] = { cx, cy - 11, cx + 8, cy - 6.5f, cx, cy + 11, cx - 8, cy - 6.5f };
        r_poly(inner, 4, color_rgba(190, 240, 255, 230));
        break;
    }
    case PU_FIRE_DINO: {
        /* 光晕＋火焰恐龍頭圖示 */
        r_circle(cx, cy, 24 + sinf(t * 5.f) * 2, color_rgba(255, 110, 40, 60));
        /* 頭部（紅橘） */
        r_ellipse_grad(cx, cy + 2, 13, 10,
                       color_rgb(226, 88, 44), color_rgb(178, 52, 30));
        /* 吻部 */
        r_round_rect(cx + 6, cy - 1, 12, 8, 3, color_rgb(226, 88, 44));
        /* 眼 */
        r_circle(cx + 5, cy - 2, 2.6f, color_rgb(255, 255, 255));
        r_circle(cx + 6, cy - 2, 1.2f, color_rgb(30, 20, 20));
        /* 火炎冠（三簇，隨時間抖動） */
        for (int i = 0; i < 3; i++) {
            float fx = cx - 7 + i * 6;
            float fh = (7 + 2.5f * sinf(t * 9.f + i * 2.1f));
            float fpts[6] = { fx - 2.5f, cy - 8, fx + 2.5f, cy - 8, fx, cy - 8 - fh };
            r_poly(fpts, 3, i == 1 ? color_rgb(255, 220, 80)
                                   : color_rgb(255, 120, 30));
        }
        /* 嘴部暖光 */
        r_circle(cx + 15, cy + 3, 3 + sinf(t * 11.f),
                 color_rgba(255, 170, 50, 160));
        break;
    }
    case PU_PAD:
    default: {
        /* 地形弹簧垫：底座＋弹簧＋顶板 */
        float press = 0;
        r_rect(r.x + 4, r.y + r.h - 4, r.w - 8, 4, color_rgb(120, 90, 60));
        for (int i = 0; i < 3; i++) {
            float yy = r.y + r.h - 6 - i * 3.4f - press;
            r_capsule(r.x + 8, yy, r.x + r.w - 8, yy - 1.5f, 2.4f,
                      color_rgb(255, 170, 50));
        }
        r_round_rect(r.x + 2, r.y - 2 - press, r.w - 4, 6, 3,
                     color_rgb(255, 200, 80));
        /* 提示箭头 */
        float ay = r.y - 16 - sinf(t * 6.f) * 3;
        float arrow[6] = { cx - 6, ay + 6, cx + 6, ay + 6, cx, ay - 2 };
        r_poly(arrow, 3, color_rgba(255, 220, 100, 200));
        break;
    }
    }
}

/* =========================================================
 *  恐龙蛋
 * ========================================================= */
void draw_egg(const Egg* e)
{
    if (e->cracked) return;   /* 破裂后仅粒子 */
    float cx = e->x + e->w * 0.5f;
    float cy = e->y - e->h * 0.5f;
    float wob = sinf(e->wobble) * 0.08f;

    /* 阴影 */
    r_ellipse(cx, e->y + 3, e->w * 0.6f, 4, color_rgba(40, 30, 20, 90));

    /* 蛋体＋斑点（滚动时轻微晃动） */
    float ox = sinf(e->wobble) * 2.f;
    r_ellipse_grad(cx + ox, cy, e->w * 0.5f, e->h * 0.5f,
                   color_rgb(252, 246, 230), color_rgb(222, 200, 170));
    /* 斑点 */
    r_circle(cx - 6 + ox, cy - 6, 3, color_rgba(200, 150, 110, 200));
    r_circle(cx + 7 + ox, cy + 2, 2.4f, color_rgba(200, 150, 110, 200));
    r_circle(cx - 2 + ox, cy + 9, 2, color_rgba(200, 150, 110, 180));
    /* 高光 */
    r_ellipse(cx - 5 + ox, cy - 10, 4, 6, color_rgba(255, 255, 255, 120));
    (void)wob;
}

/* =========================================================
 *  火球（噴火龍投射物）
 * ========================================================= */
void draw_fireball(const Fireball* b)
{
    float fl = sinf(b->phase) * 1.5f;          /* 火焰抖動 */
    /* 尾焰（向左拖尾，三段漸小） */
    for (int i = 0; i < 3; i++) {
        float tx = b->x - 8.f - i * 7.f;
        float tr = 6.f - i * 1.6f + fl;
        if (tr < 1.f) tr = 1.f;
        r_circle(tx, b->y + sinf(b->phase * 1.3f + i) * 1.5f, tr,
                 color_rgba(255, (uint8_t)(150 - i * 40), 40, (uint8_t)(170 - i * 50)));
    }
    /* 外焰＋內核＋高光 */
    r_circle(b->x, b->y, 9 + fl, color_rgba(255, 120, 30, 220));
    r_circle(b->x, b->y, 5.5f, color_rgb(255, 200, 70));
    r_circle(b->x + 1.5f, b->y - 1.5f, 2.2f, color_rgba(255, 255, 220, 230));
}

/* =========================================================
 *  标题画面大恐龍
 * ========================================================= */
void draw_title_dino(float t)
{
    Dino demo;
    dino_init(&demo);
    demo.x = SCREEN_W * 0.5f;
    demo.y = GROUND_Y;
    demo.runPhase = t * 6.f;
    demo.costume = (Costume)(1 + ((int)t / 2) % (COSTUME_COUNT - 1));
    demo.scale = 1.6f;
    draw_dino(&demo, t, color_rgba(0, 0, 0, 0));
}