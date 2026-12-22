/* powerup.h — 物件層：彈簧鞋、護盾（浮動道具）＋地形彈簧墊 */
#ifndef POWERUP_H
#define POWERUP_H

#include "util.h"
#include "game.h"

#define MAX_POWERUPS 6

typedef enum {
    PU_SPRING_SHOES = 0,   /* 二段跳＋超级跳 8 秒 */
    PU_SHIELD,             /* 抵銷一次碰撞，光環延遲 5 秒消失 */
    PU_PAD,                /* 地形弹簧垫：踩到弹飞 */
    PU_FIRE_DINO,          /* 喷火龙：X 键火球（800m 后解锁） */
    PU_TYPE_COUNT
} PuType;

typedef struct {
    PuType type;
    float  x, y;      /* y = 中心（浮空）或顶部（弹簧垫） */
    float  bobPhase;  /* 浮动动画 */
    bool   active;
    bool   used;      /* 垫已踩下 */
    float  useT;
} Powerup;

typedef struct {
    Powerup list[MAX_POWERUPS];
    float   timer;
} PowerupField;

void powerups_init(PowerupField* f);
void powerups_update(PowerupField* f, float dt, float speed);
void powerups_maybe_spawn(PowerupField* f, float dt, float speed, float meters);
Rect powerup_rect(const Powerup* p);

#endif /* POWERUP_H */