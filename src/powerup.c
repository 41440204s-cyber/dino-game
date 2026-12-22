/* powerup.c — 道具生成与更新 */
#include "powerup.h"
#include "render.h"    /* SCREEN_W */
#include <string.h>

void powerups_init(PowerupField* f)
{
    memset(f, 0, sizeof(*f));
    f->timer = 6.f;   /* 首次道具稍晚出现 */
}

static Powerup* find_free(PowerupField* f)
{
    for (int i = 0; i < MAX_POWERUPS; i++)
        if (!f->list[i].active) return &f->list[i];
    return NULL;
}

void powerups_maybe_spawn(PowerupField* f, float dt, float speed, float meters)
{
    f->timer -= dt;
    if (f->timer > 0) return;
    f->timer = randf(7.f, 14.f);

    Powerup* p = find_free(f);
    if (!p) return;

    /* 800m 后约 30% 机率生成喷火龙道具 */
    if (meters >= FIRE_DINO_DIST && randf(0.f, 1.f) < 0.30f) {
        p->type = PU_FIRE_DINO;
    } else {
        float roll = randf(0.f, 1.f);
        if (roll < 0.42f)      p->type = PU_SPRING_SHOES;
        else if (roll < 0.72f) p->type = PU_SHIELD;
        else                   p->type = PU_PAD;
    }

    p->active = true;
    p->used = false;
    p->useT = 0;
    p->bobPhase = randf(0.f, 6.28f);
    p->x = SCREEN_W + 50.f;

    if (p->type == PU_PAD) {
        p->y = GROUND_Y - 12.f;   /* 贴地 */
    } else {
        /* 悬浮高度：低（容易吃到）或中高（须跳） */
        p->y = randf(0.f, 1.f) < 0.5f ? GROUND_Y - 60.f : GROUND_Y - 170.f;
    }
}

void powerups_update(PowerupField* f, float dt, float speed)
{
    for (int i = 0; i < MAX_POWERUPS; i++) {
        Powerup* p = &f->list[i];
        if (!p->active) continue;
        p->x -= speed * dt;
        p->bobPhase += dt * 3.f;
        if (p->used) {
            p->useT += dt;
            if (p->useT > 0.5f) p->active = false;
            continue;
        }
        if (p->x + 40.f < -40.f) p->active = false;
    }
}

Rect powerup_rect(const Powerup* p)
{
    Rect r;
    float bob = (p->type == PU_PAD) ? 0.f : sinf(p->bobPhase) * 6.f;
    if (p->type == PU_PAD) {
        r.x = p->x; r.y = p->y; r.w = 56.f; r.h = 14.f;
    } else {
        r.x = p->x; r.y = p->y - 18.f + bob; r.w = 36.f; r.h = 36.f;
    }
    return r;
}