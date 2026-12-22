/* fireball.h — 物件層：噴火龍火球投射物 */
#ifndef FIREBALL_H
#define FIREBALL_H

#include "util.h"

#define MAX_FIREBALLS 8

typedef struct {
    float x, y;       /* 中心座標 */
    float phase;      /* 動畫相位（火焰抖動） */
    bool  active;
} Fireball;

typedef struct {
    Fireball list[MAX_FIREBALLS];
} FireballField;

void fireballs_init(FireballField* f);
/* 從嘴部生成一顆火球（滿員時忽略） */
void fireballs_spawn(FireballField* f, float x, float y);
/* 向右飛行：世界速度 + FIREBALL_SPEED；出界即回收 */
void fireballs_update(FireballField* f, float dt, float speed);
Rect fireball_rect(const Fireball* b);

#endif /* FIREBALL_H */
