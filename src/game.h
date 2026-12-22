/* game.h — 遊戲邏輯層：狀態機、計分、速度曲線、事件 */
#ifndef GAME_H
#define GAME_H

#include "util.h"
#include "input.h"

/* ===== 全域常數 ===== */
#define GROUND_Y        620.0f   /* 地面頂緣（邏輯座標） */
#define GRAVITY         2400.f   /* 像素/秒² */
#define JUMP_VY         -820.f   /* 起跳初速 */
#define SUPER_JUMP_VY   -1050.f  /* 彈簧鞋超級跳 */
#define BASE_SPEED      380.f    /* 初始世界滾動速度 px/s */
#define MAX_SPEED       980.f
#define METERS_PER_PX   0.05f    /* 像素→公尺换算 */
#define PHASE2_DIST     800.f    /* 第一段加速終點 (m) */
#define PHASE3_DIST     2000.f   /* 衝刺段起點 (m) */
#define FEVER_DURATION  5.0f
#define FEVER_SPEED_MUL 1.3f
#define SPRING_SHOE_TIME 8.0f    /* 彈簧鞋持續秒數 */
#define SHIELD_TIME      5.0f    /* 護盾持續秒數（期間抵銷所有碰撞） */
#define COSTUME_TIME    12.0f    /* 服飾持續秒數 */
#define SCORE_MUL_COSTUME 1.5f
<<<<<<< HEAD
#define IMPACT_TIME     0.18f    /* 護盾撞擊幀閃光秒數 */
=======
#define FIRE_DINO_TIME  30.0f    /* 噴火龍持續秒數 */
#define FIRE_DINO_SHOTS 3        /* 噴火龍火球發數上限 */
#define FIRE_DINO_DIST  800.f    /* 噴火龍道具解鎖距離 (m) */
#define FIREBALL_SPEED  900.f    /* 火球額外速度 px/s（疊加世界速度向右） */
#define SCORE_FIRE_KILL 50.f     /* 火球炸毀障礙得分 */
>>>>>>> origin/feat/fire-dino-powerup

typedef enum {
    STATE_TITLE,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_GAMEOVER
} GameState;

/* ===== 事件回调（邏輯層 → 音效/藝術層） ===== */
typedef enum {
    SFX_JUMP, SFX_SUPER_JUMP, SFX_DIVE, SFX_SPRING_PAD,
    SFX_EGG_CRACK, SFX_COSTUME, SFX_ENERGY, SFX_SHIELD,
    SFX_HIT, SFX_FEVER_START, SFX_MILESTONE, SFX_GAMEOVER,
<<<<<<< HEAD
    SFX_LAND, SFX_PAUSE, SFX_RESUME
=======
    SFX_FIRE_PICKUP, SFX_FIRE_SHOT, SFX_FIRE_EXPLODE
>>>>>>> origin/feat/fire-dino-powerup
} SfxEvent;

typedef enum {
    FXP_DUST, FXP_CRACK, FXP_CONFETTI, FXP_SPARK,
    FXP_LAND, FXP_FEVER, FXP_SMASH,
    FXP_FIRE_BALL, FXP_FIRE_EXPLODE
} FxEvent;

/* ===== 遊戲狀態 ===== */
typedef struct {
    GameState state;
    float     time;          /* 遊戲執行時間 (s) */
    float     distancePx;    /* 累計滾動距離 px */
    float     meters;
    float     score;
    float     highScore;
    float     speed;         /* 目前世界速度 px/s */
    bool      fever;
    float     feverTimer;
    float     shakeT;        /* 畫面震動剩餘時間 */
    float     shakeMag;
    float     impactT;       /* 撞擊幀閃光剩餘時間（護盾觸發/吸收瞬間） */
    /* 生成器計時 */
    float     obstacleTimer;
    float     powerupTimer;
    float     eggTimer;
    int       nextMilestone; /* 每 100m 提示 */
    /* 事件佇列（本幀觸發，主迴圈派發給音效/粒子） */
    SfxEvent  sfxQueue[8];
    int       sfxCount;
    FxEvent   fxQueue[16];
    float     fxX[16], fxY[16];
    int       fxCount;
} Game;

void game_init(Game* g);
void game_reset(Game* g);
/* 回傳 false 若應結束程式 */
bool game_update(Game* g, float dt);
void game_draw(Game* g);

/* 事件佇列派發 */
void game_drain_sfx(Game* g);
void game_drain_fx(Game* g);

/* 高分數存檔 */
void game_load_highscore(Game* g);
void game_save_highscore(const Game* g);

#endif /* GAME_H */