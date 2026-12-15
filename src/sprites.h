/* sprites.h — 美術層：程序化向量美術（恐龍、障碍、道具、蛋、粒子） */
#ifndef SPRITES_H
#define SPRITES_H

#include "dino.h"
#include "obstacle.h"
#include "powerup.h"
#include "egg.h"
#include "fireball.h"
#include "render.h"

/* 粒子系统 */
#define MAX_PARTICLES 220
typedef struct {
    float x, y, vx, vy;
    float life, maxLife;
    float size;
    Color col;
    bool  gravity;
    bool  active;
} Particle;

typedef struct { Particle list[MAX_PARTICLES]; } Particles;

void particles_init(Particles* p);
void particles_burst(Particles* p, FxEvent ev, float x, float y);
void particles_update(Particles* p, float dt);
void particles_draw(const Particles* p);

/* 绘制各物件（含动画、服饰、体型） */
void draw_dino(const Dino* d, float t, Color tint);
void draw_obstacle(const Obstacle* o, Color tint);
void draw_powerup(const Powerup* p, float t);
void draw_egg(const Egg* e);
void draw_fireball(const Fireball* b);

/* 标题/结算画面装饰 */
void draw_title_dino(float t);

#endif /* SPRITES_H */