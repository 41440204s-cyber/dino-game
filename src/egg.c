/* egg.c — 恐龙蛋生成与更新 */
#include "egg.h"
#include "render.h"    /* SCREEN_W */
#include <string.h>

void eggs_init(EggField* f)
{
    memset(f, 0, sizeof(*f));
    f->timer = 9.f;   /* 首次蛋稍晚 */
}

static Egg* find_free(EggField* f)
{
    for (int i = 0; i < MAX_EGGS; i++)
        if (!f->list[i].active) return &f->list[i];
    return NULL;
}

void eggs_maybe_spawn(EggField* f, float dt, float speed, float meters)
{
    (void)meters;
    f->timer -= dt;
    if (f->timer > 0) return;
    f->timer = randf(10.f, 18.f);

    Egg* e = find_free(f);
    if (!e) return;
    e->active = true;
    e->cracked = false;
    e->crackT = 0;
    e->wobble = randf(0.f, 6.28f);
    e->x = SCREEN_W + 50.f;
    e->y = GROUND_Y;
    e->w = 30.f;
    e->h = 38.f;
}

void eggs_update(EggField* f, float dt, float speed)
{
    for (int i = 0; i < MAX_EGGS; i++) {
        Egg* e = &f->list[i];
        if (!e->active) continue;
        e->x -= speed * dt;
        e->wobble += dt * 7.f;
        if (e->cracked) {
            e->crackT += dt;
            if (e->crackT > 0.7f) e->active = false;
            continue;
        }
        if (e->x + e->w < -40.f) e->active = false;
    }
}

Rect egg_rect(const Egg* e)
{
    Rect r;
    r.x = e->x; r.y = e->y - e->h; r.w = e->w; r.h = e->h;
    return r;
}

EggReward egg_roll_reward(void)
{
    return randf(0.f, 1.f) < 0.5f ? EGG_COSTUME : EGG_ENERGY;
}