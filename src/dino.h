/* dino.h — 物件層：玩家恐龍（跳躍/二段跳/俯衝/体型/服飾） */
#ifndef DINO_H
#define DINO_H

#include "util.h"
#include "game.h"

#define DINO_BASE_W   46.f
#define DINO_BASE_H   52.f
#define DINO_X        180.f    /* 固定水平位置 */

typedef enum {
    COSTUME_NONE = 0,
    COSTUME_PARTY_HAT,
    COSTUME_SCARF,
    COSTUME_SUNGLASSES,
    COSTUME_CROWN,
    COSTUME_COUNT
} Costume;

typedef struct {
    float x, y;        /* y = 腳底（地面 = GROUND_Y） */
    float vy;
    bool  onGround;
    int   jumpsUsed;   /* 目前空中已用跳數 */
    bool  diving;
    bool  crouching;     /* 蹲下（地面矮身，縮小碰撞盒，可閃高處攻擊） */

    float scale;       /* 能量成長 1.0 .. 2.0 */
    float runPhase;    /* 奔跑動畫相位 */

    float springTimer; /* 彈簧鞋剩餘秒數 */
    bool  shieldActive; /* 護盾生效中（可抵銷碰撞） */
    float shieldTimer;  /* 護盾抵銷後的延遲消失倒數（>0 時光環殘留但不抵銷） */

    float fireTimer;   /* 噴火龍剩餘秒數 */
    int   fireShots;   /* 剩餘火球發數 */

    Costume costume;
    float costumeTimer;

    float blinkT;      /* 眨眼計時（装饰） */
} Dino;

void dino_init(Dino* d);

/* 跳躍：地面起跳 or 彈簧鞋二段跳/超級跳。回傳是否成功起跳 */
bool dino_jump(Dino* d);
void dino_set_dive(Dino* d, bool diving);
void dino_set_crouch(Dino* d, bool crouching);   /* 蹲下（僅地面有效） */
void dino_grant_spring_shoes(Dino* d);
void dino_grant_shield(Dino* d);
void dino_grant_fire(Dino* d);                   /* 噴火龍：發數回滿、計時重置 */
void dino_grow(Dino* d);                       /* 能量：体型 +0.5（上限 2.0） */
void dino_wear_random_costume(Dino* d);        /* 随机服飾（旧换新，计时重置） */

void dino_update(Dino* d, float dt, float speed);
Rect dino_rect(const Dino* d);                 /* 碰撞盒（俯衝時縮小） */

#endif /* DINO_H */