/* world.h — 物件層：天空/日夜循環、視差山景、地面、星空 */
#ifndef WORLD_H
#define WORLD_H

#include "util.h"
#include "game.h"
#include "render.h"   /* Color（world_ambient_tint 回傳/參數） */

#define WORLD_CYCLE_S 90.f   /* 完整日夜循環秒數 */
#define SEASON_LEN_M  420.f  /* 單一季節持續公尺數（四季循環） */

/* 季節調色盤：每季一組「日/夜」色彩，供背景與植物染色使用 */
typedef struct {
    Color skyTopDay, skyBotDay, sunDay;   /* 白晝天空與太陽色 */
    Color skyTopNight, skyBotNight;       /* 夜晚天空色（冬季冷紫藍、秋季暖橙紅） */
    Color dune, bush;                     /* 沙丘 / 灌叢 */
    Color groundTop, groundBot, groundLine; /* 地面漸層與地際線 */
    Color stone, dash;                    /* 地面碎石 / 短橫紋 */
    Color plant;                          /* 仙人掌/植物染色 */
    Color accent;                         /* 山景著色 */
    Color nightTint;                      /* 夜間物體染色（冬季冷紫藍、秋季暖橙紅） */
} SeasonPalette;

typedef struct {
    float cycleT;        /* 0..1 循環相位 */
    float scrollFar;     /* 遠景滾動量 */
    float scrollMid;     /* 中景滾動量 */
    float scrollGround;  /* 地面紋理滾動量 */
    float seasonM;       /* 累計奔跑公尺（四季推進依據） */
    /* 星星（夜間顯示） */
    float starX[64], starY[64], starR[64];
    bool  starsInit;
} World;

void world_init(World* w);
void world_update(World* w, float dt, float speed);
void world_draw_background(World* w);  /* 天空+天体+山+地面（render 呼叫） */
Color world_ambient_tint(World* w, Color base); /* 依晝夜微調物體色調 */

/* ---- 四季系統（隨奔跑距離推進，循環且漸層過渡） ---- */
float  season_phase(float meters);            /* 回傳 0..4（整數=季，小數=季內進度） */
SeasonPalette season_palette(float phase);    /* 依相位補間出的調色盤 */
Color  season_plant_tint(float phase);        /* 植物/仙人掌染色（含 alpha） */

#endif /* WORLD_H */