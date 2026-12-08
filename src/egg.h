/* egg.h — 物件層：恐龍蛋（撞破→服飾或能量） */
#ifndef EGG_H
#define EGG_H

#include "util.h"
#include "game.h"

#define MAX_EGGS 3

typedef struct {
    float x, y;        /* y = 底部 */
    float w, h;        /* 尺寸（碰撞盒/绘制） */
    float wobble;      /* 滚动晃动相位 */
    bool  active;
    bool  cracked;     /* 已破裂（播放蛋壳飞溅后移除） */
    float crackT;
} Egg;

typedef struct {
    Egg   list[MAX_EGGS];
    float timer;
} EggField;

void eggs_init(EggField* f);
void eggs_update(EggField* f, float dt, float speed);
void eggs_maybe_spawn(EggField* f, float dt, float speed, float meters);
Rect egg_rect(const Egg* e);

/* 破裂结果：true = 服饰，false = 能量 */
typedef enum { EGG_COSTUME, EGG_ENERGY } EggReward;
EggReward egg_roll_reward(void);

#endif /* EGG_H */