/* dino.c — 恐龍物理與狀態 */
#include "dino.h"
#include <math.h>

void dino_init(Dino* d)
{
    d->x = DINO_X;
    d->y = GROUND_Y;
    d->vy = 0;
    d->onGround = true;
    d->jumpsUsed = 0;
    d->diving = false;
    d->crouching = false;
    d->scale = 1.0f;
    d->runPhase = 0;
    d->springTimer = 0;
<<<<<<< HEAD
    d->shieldActive = false;
    d->shieldTimer = 0;
=======
    d->shield = false;
    d->fireTimer = 0;
    d->fireShots = 0;
>>>>>>> origin/feat/fire-dino-powerup
    d->costume = COSTUME_NONE;
    d->costumeTimer = 0;
    d->blinkT = 2.f;
}

bool dino_jump(Dino* d)
{
    if (d->onGround) {
        d->vy = (d->springTimer > 0) ? SUPER_JUMP_VY : JUMP_VY;
        d->onGround = false;
        d->jumpsUsed = 1;
        d->diving = false;
        d->crouching = false;
        return true;
    }
    /* 空中二段跳（僅彈簧鞋狀態） */
    if (d->springTimer > 0 && d->jumpsUsed < 2) {
        d->vy = SUPER_JUMP_VY * 0.85f;
        d->jumpsUsed = 2;
        d->diving = false;
        return true;
    }
    return false;
}

void dino_set_dive(Dino* d, bool diving)
{
    if (!d->onGround && diving) {
        d->diving = true;
        d->crouching = false;
        if (d->vy < 300.f) d->vy = 600.f;  /* 俯衝加速下落 */
    } else {
        d->diving = false;
    }
}

/* 蹲下：僅地面有效。矮身縮小碰撞盒，可從翼龍下方鑽過 */
void dino_set_crouch(Dino* d, bool crouching)
{
    crouching = crouching && d->onGround;
    if (crouching) {
        d->crouching = true;
        d->diving = false;   /* 蹲下與俯衝互斥 */
    } else {
        d->crouching = false;
    }
}

void dino_grant_spring_shoes(Dino* d) { d->springTimer = SPRING_SHOE_TIME; }
<<<<<<< HEAD
void dino_grant_shield(Dino* d)      { d->shieldActive = true; d->shieldTimer = 0; }
=======
void dino_grant_shield(Dino* d)      { d->shield = true; }
void dino_grant_fire(Dino* d)
{
    d->fireTimer = FIRE_DINO_TIME;   /* 重複拾取：計時重置 */
    d->fireShots = FIRE_DINO_SHOTS;  /* 發數回滿 */
}
>>>>>>> origin/feat/fire-dino-powerup

void dino_grow(Dino* d)
{
    d->scale = clampf(d->scale + 0.5f, 1.0f, 2.0f);
}

void dino_wear_random_costume(Dino* d)
{
    int c;
    do { c = randi(1, COSTUME_COUNT - 1); } while (c == d->costume && COSTUME_COUNT > 1);
    d->costume = (Costume)c;
    d->costumeTimer = COSTUME_TIME;   /* 旧换新：計時重置 */
}

void dino_update(Dino* d, float dt, float speed)
{
    /* 計時器 */
    if (d->springTimer > 0) d->springTimer -= dt;
<<<<<<< HEAD
    if (d->shieldTimer > 0) d->shieldTimer -= dt;   /* 抵銷後延遲消失倒數 */
=======
    if (d->fireTimer > 0) {
        d->fireTimer -= dt;
        if (d->fireTimer <= 0) { d->fireTimer = 0; d->fireShots = 0; }
    }
>>>>>>> origin/feat/fire-dino-powerup
    if (d->costumeTimer > 0) {
        d->costumeTimer -= dt;
        if (d->costumeTimer <= 0) d->costume = COSTUME_NONE;
    }
    d->blinkT -= dt;
    if (d->blinkT < -0.15f) d->blinkT = randf(1.5f, 4.f);

    /* 垂直物理 */
    if (!d->onGround) {
        d->vy += GRAVITY * dt;
        d->y += d->vy * dt;
        if (d->y >= GROUND_Y) {
            d->y = GROUND_Y;
            d->vy = 0;
            d->onGround = true;
            d->jumpsUsed = 0;
            d->diving = false;
        }
    }

    /* 奔跑動畫相位（速度越快步頻越高） */
    d->runPhase += dt * (6.f + speed * 0.012f);
    if (d->runPhase > 1e6f) d->runPhase = 0;
}

Rect dino_rect(const Dino* d)
{
    float w = DINO_BASE_W * d->scale;
    float h = DINO_BASE_H * d->scale;
    if (d->diving) h *= 0.62f;      /* 俯衝縮小碰撞盒（閃避翼龍） */
    if (d->crouching) {
        h *= 0.55f;                  /* 蹲下矮身 */
        w *= 1.12f;                  /* 身體前傾、略變寬 */
    }
    Rect r = { d->x - w * 0.5f, d->y - h, w, h };
    return r;
}