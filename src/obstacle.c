/* obstacle.c — 障碍生成与更新 */
#include "obstacle.h"
#include "game.h"      /* GROUND_Y */
#include "render.h"    /* SCREEN_W */
#include <string.h>

static void reset_obs(Obstacle* o)
{
    memset(o, 0, sizeof(*o));
}

void obstacles_init(ObstacleField* f)
{
    memset(f, 0, sizeof(*f));
    f->spawnTimer = 1.2f;   /* 开局缓冲 */
}

static Obstacle* find_free(ObstacleField* f)
{
    for (int i = 0; i < MAX_OBSTACLES; i++)
        if (!f->list[i].active) return &f->list[i];
    return NULL;
}

static float cactus_w_small(void) { return 26.f; }

static void make_cactus_small(Obstacle* o)
{
    o->type = OB_CACTUS_SMALL;
    o->w = cactus_w_small();
    o->h = randf(44.f, 58.f);
    o->y = GROUND_Y;
    o->variant = 1;
}

static void make_cactus_group(Obstacle* o)
{
    o->type = OB_CACTUS_GROUP;
    o->variant = randi(2, 4);
    o->w = 20.f * o->variant + 6.f * (o->variant - 1);
    o->h = randf(40.f, 52.f);
    o->y = GROUND_Y;
}

static void make_cactus_big(Obstacle* o)
{
    o->type = OB_CACTUS_BIG;
    o->variant = 3;
    o->w = 64.f;
    o->h = randf(66.f, 80.f);
    o->y = GROUND_Y;
}

static void make_pterosaur(Obstacle* o)
{
    o->type = OB_PTEROSAU;
    o->w = 52.f;
    o->h = 34.f;
    /* 三种高度：低（须跳或俯冲）、中、高（俯冲闪避） */
    float band = randf(0.f, 1.f);
    float off = band < 0.45f ? 40.f : (band < 0.8f ? 110.f : 170.f);
    o->y = GROUND_Y - off;
    o->wingPhase = randf(0.f, 6.28f);
}

void obstacles_maybe_spawn(ObstacleField* f, float dt, float speed, float meters)
{
    f->spawnTimer -= dt;
    if (f->spawnTimer > 0) return;

    Obstacle* o = find_free(f);
    if (!o) { f->spawnTimer = 0.3f; return; }

    /* 依距离解锁类型 */
    int pool[OB_TYPE_COUNT]; int n = 0;
    pool[n++] = OB_CACTUS_SMALL;
    if (meters > 150.f) pool[n++] = OB_CACTUS_GROUP;
    if (meters > 400.f) pool[n++] = OB_PTEROSAU;
    if (meters > 900.f) pool[n++] = OB_CACTUS_BIG;
    int t = pool[randi(0, n - 1)];

    switch (t) {
    case OB_CACTUS_SMALL: make_cactus_small(o); break;
    case OB_CACTUS_GROUP: make_cactus_group(o); break;
    case OB_CACTUS_BIG:   make_cactus_big(o);   break;
    default:              make_pterosaur(o);    break;
    }

    o->x = SCREEN_W + 60.f;
    o->active = true;
    o->smashed = false;

    /* 最小间距：保证当前速度下可反应（约 0.55s 行程）＋随机抖动 */
    float minGap = speed * 0.55f + 90.f;
    f->spawnTimer = (minGap + randf(60.f, 320.f)) / speed;
    f->lastGapPx = minGap;
}

void obstacles_update(ObstacleField* f, float dt, float speed, float meters)
{
    (void)meters;
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        Obstacle* o = &f->list[i];
        if (!o->active) continue;
        o->x -= speed * dt;
        if (o->type == OB_PTEROSAU) {
            o->wingPhase += dt * 9.f;
            o->x -= speed * 0.08f * dt;   /* 翼龙略微逆风 */
        }
        if (o->smashed) {
            o->smashT += dt;
            if (o->smashT > 0.6f) o->active = false;
            continue;
        }
        if (o->x + o->w < -80.f) o->active = false;
    }
}

Rect obstacle_rect(const Obstacle* o)
{
    Rect r = { o->x, o->y - o->h, o->w, o->h };
    return r;
}

bool obstacle_smashable(const Obstacle* o)
{
    return o->type == OB_CACTUS_SMALL || o->type == OB_CACTUS_GROUP;
}