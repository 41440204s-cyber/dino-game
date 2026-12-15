/* world.h — 物件層：天空/日夜循環、視差山景、地面、星空 */
#ifndef WORLD_H
#define WORLD_H

#include "util.h"
#include "game.h"
#include "render.h"   /* Color（world_ambient_tint 回傳/參數） */

#define WORLD_CYCLE_S 90.f   /* 完整日夜循環秒數 */

typedef struct {
    float cycleT;        /* 0..1 循環相位 */
    float scrollFar;     /* 遠景滾動量 */
    float scrollMid;     /* 中景滾動量 */
    float scrollGround;  /* 地面紋理滾動量 */
    /* 星星（夜間顯示） */
    float starX[64], starY[64], starR[64];
    bool  starsInit;
} World;

void world_init(World* w);
void world_update(World* w, float dt, float speed);
void world_draw_background(World* w);  /* 天空+天体+山+地面（render 呼叫） */
Color world_ambient_tint(World* w, Color base); /* 依晝夜微調物體色調 */

#endif /* WORLD_H */