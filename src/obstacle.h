/* obstacle.h — 物件層：仙人掌、翼龍與生成器 */
#ifndef OBSTACLE_H
#define OBSTACLE_H

#include "util.h"

#define MAX_OBSTACLES 24

typedef enum {
    OB_CACTUS_SMALL = 0,  /* 單棵小仙人掌 */
    OB_CACTUS_BIG,        /* 三棵大仙人掌叢 */
    OB_CACTUS_GROUP,      /* 兩~四棵小仙人掌 */
    OB_PTEROSAU,          /* 翼龍（可撞碎若体型 2.0） */
    OB_TYPE_COUNT
} ObType;

typedef struct {
    ObType type;
    float  x;          /* 世界滚动中的螢幕 x */
    float  w, h;       /* 碰撞盒 */
    float  y;          /* 底部 y（地面或飛行高度） */
    bool   active;
    bool   smashed;    /* 被能量大恐龍撞碎 */
    float  smashT;     /* 碎裂動畫計時 */
    float  wingPhase;  /* 翼龍拍翅相位 */
    int    variant;    /* 仙人掌棵數等变化 */
} Obstacle;

typedef struct {
    Obstacle list[MAX_OBSTACLES];
    float    spawnTimer;
    float    lastGapPx;   /* 與上一顆的最小間距，避免無解組合 */
} ObstacleField;

void  obstacles_init(ObstacleField* f);
void  obstacles_update(ObstacleField* f, float dt, float speed, float meters);
/* 生成：依距離解鎖類型，間距随速度收縮但保留最小可跳距離 */
void  obstacles_maybe_spawn(ObstacleField* f, float dt, float speed, float meters);
Rect  obstacle_rect(const Obstacle* o);
bool  obstacle_smashable(const Obstacle* o);  /* 体型 2.0 可撞碎者 */

#endif /* OBSTACLE_H */