/* fireball.c — 火球投射物：生成、飛行、回收 */
#include "fireball.h"
#include "game.h"
#include "render.h"

#define FIREBALL_R 9.f   /* 碰撞半徑 */

void fireballs_init(FireballField* f)
{
    int i;
    for (i = 0; i < MAX_FIREBALLS; i++) f->list[i].active = false;
}

void fireballs_spawn(FireballField* f, float x, float y)
{
    int i;
    for (i = 0; i < MAX_FIREBALLS; i++) {
        if (!f->list[i].active) {
            f->list[i].active = true;
            f->list[i].x = x;
            f->list[i].y = y;
            f->list[i].phase = randf(0.f, 6.28f);
            return;
        }
    }
}

void fireballs_update(FireballField* f, float dt, float speed)
{
    int i;
    for (i = 0; i < MAX_FIREBALLS; i++) {
        Fireball* b = &f->list[i];
        if (!b->active) continue;
        b->x += (speed + FIREBALL_SPEED) * dt;
        b->phase += dt * 20.f;
        if (b->x - FIREBALL_R > SCREEN_W + 40.f) b->active = false;
    }
}

Rect fireball_rect(const Fireball* b)
{
    Rect r = { b->x - FIREBALL_R, b->y - FIREBALL_R,
               FIREBALL_R * 2.f, FIREBALL_R * 2.f };
    return r;
}
