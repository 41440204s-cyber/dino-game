/* game.c — 遊戲邏輯層：主迴圈、狀態機、計分、速度曲線、碰撞 */
#include "game.h"
#include "dino.h"
#include "obstacle.h"
#include "world.h"
#include "powerup.h"
#include "egg.h"
#include "fireball.h"
#include "render.h"
#include "sprites.h"
#include "audio.h"
#include <string.h>
#include <stdio.h>

/* 邏輯層持有的子系統 */
static Dino          g_dino;
static ObstacleField g_obs;
static World         g_world;
static PowerupField  g_pu;
static EggField      g_eggs;
static FireballField g_fb;
static Particles     g_parts;

/* 前向宣告 */
static void load_settings(void);
static void save_settings(void);

/* ---- 事件入隊 ---- */
static void push_sfx(Game* g, SfxEvent ev)
{
    if (g->sfxCount < 8) g->sfxQueue[g->sfxCount++] = ev;
}
static void push_fx(Game* g, FxEvent ev, float x, float y)
{
    if (g->fxCount >= 16) return;
    g->fxQueue[g->fxCount] = ev;
    g->fxX[g->fxCount] = x;
    g->fxY[g->fxCount] = y;
    g->fxCount++;
}

/* 流動彩虹色：三相正弦生成循環 RGB，相位隨時間漂移形成流暢漸層 */
static Color rainbow_at(float phase)
{
    Color c;
    c.r = (uint8_t)(128.f + 127.f * sinf(phase));
    c.g = (uint8_t)(128.f + 127.f * sinf(phase + 2.094f));
    c.b = (uint8_t)(128.f + 127.f * sinf(phase + 4.189f));
    c.a = 255;
    return c;
}

/* ---- 速度曲線：三段加速 + 狂熱 ---- */
static float speed_at_meters(float meters)
{
    float s = BASE_SPEED;
    if (meters > PHASE3_DIST)      s = 700.f + (meters - PHASE3_DIST) * 0.06f;
    else if (meters > PHASE2_DIST) s = 540.f + (meters - PHASE2_DIST) * 0.11f;
    else                           s = BASE_SPEED + meters * 0.20f;
    return clampf(s, BASE_SPEED, MAX_SPEED);
}

void game_init(Game* g)
{
    memset(g, 0, sizeof(*g));
    g->state = STATE_TITLE;
    dino_init(&g_dino);
    obstacles_init(&g_obs);
    world_init(&g_world);
    powerups_init(&g_pu);
    eggs_init(&g_eggs);
    fireballs_init(&g_fb);
    particles_init(&g_parts);
    game_load_highscore(g);
    load_settings();
    audio_bgm_start(BGM_TITLE);
}

void game_reset(Game* g)
{
    g->time = 0;
    g->distancePx = 0;
    g->meters = 0;
    g->score = 0;
    g->speed = BASE_SPEED;
    g->fever = false;
    g->feverTimer = 0;
    g->shakeT = 0;
    g->obstacleTimer = 1.2f;
    g->powerupTimer = 6.f;
    g->eggTimer = 9.f;
    g->nextMilestone = 100;
    g->sfxCount = 0;
    g->fxCount = 0;
    dino_init(&g_dino);
    obstacles_init(&g_obs);
    powerups_init(&g_pu);
    eggs_init(&g_eggs);
    fireballs_init(&g_fb);
    particles_init(&g_parts);
}

void game_load_highscore(Game* g)
{
    char path[MAX_PATH];
    if (!ExpandEnvironmentStringsA(
            "%APPDATA%\\DinoTRexRun\\highscore.dat", path, MAX_PATH)) return;
    FILE* f = NULL;
    /* 先确保目录存在 */
    char dir[MAX_PATH];
    strcpy(dir, path);
    char* slash = strrchr(dir, '\\');
    if (slash) { *slash = 0; CreateDirectoryA(dir, NULL); }
    f = fopen(path, "rb");
    if (f) {
        float hs = 0;
        if (fread(&hs, sizeof(hs), 1, f) == 1) g->highScore = hs;
        fclose(f);
    }
}

void game_save_highscore(const Game* g)
{
    char path[MAX_PATH];
    if (!ExpandEnvironmentStringsA(
            "%APPDATA%\\DinoTRexRun\\highscore.dat", path, MAX_PATH)) return;
    char dir[MAX_PATH];
    strcpy(dir, path);
    char* slash = strrchr(dir, '\\');
    if (slash) { *slash = 0; CreateDirectoryA(dir, NULL); }
    FILE* f = fopen(path, "wb");
    if (f) {
        fwrite(&g->highScore, sizeof(g->highScore), 1, f);
        fclose(f);
    }
}

/* ---- 設定存檔（音量等） ---- */
static void load_settings(void)
{
    char path[MAX_PATH];
    if (!ExpandEnvironmentStringsA(
            "%APPDATA%\\DinoTRexRun\\settings.dat", path, MAX_PATH)) return;
    FILE* f = fopen(path, "rb");
    if (f) {
        int vol = 10;
        if (fread(&vol, sizeof(vol), 1, f) == 1) {
            if (vol < 0) vol = 0;
            if (vol > 10) vol = 10;
            audio_set_volume(vol);
        }
        fclose(f);
    }
}

static void save_settings(void)
{
    char path[MAX_PATH];
    if (!ExpandEnvironmentStringsA(
            "%APPDATA%\\DinoTRexRun\\settings.dat", path, MAX_PATH)) return;
    char dir[MAX_PATH];
    strcpy(dir, path);
    char* slash = strrchr(dir, '\\');
    if (slash) { *slash = 0; CreateDirectoryA(dir, NULL); }
    FILE* f = fopen(path, "wb");
    if (f) {
        int vol = audio_get_volume();
        fwrite(&vol, sizeof(vol), 1, f);
        fclose(f);
    }
}

void game_drain_sfx(Game* g)
{
    for (int i = 0; i < g->sfxCount; i++) audio_play(g->sfxQueue[i]);
    g->sfxCount = 0;
}

void game_drain_fx(Game* g)
{
    for (int i = 0; i < g->fxCount; i++)
        particles_burst(&g_parts, g->fxQueue[i], g->fxX[i], g->fxY[i]);
    g->fxCount = 0;
}

/* ---- 碰撞处置 ---- */
static void on_hit(Game* g)
{
    if (g_dino.shieldActive) {
        /* 護盾抵銷一次碰撞：用完即失效，但光環延遲 5 秒才消失 */
        g_dino.shieldActive = false;
        g_dino.shieldTimer = SHIELD_TIME;
        push_sfx(g, SFX_SHIELD);
        push_fx(g, FXP_SPARK, g_dino.x, g_dino.y - 30 * g_dino.scale);
        g->shakeT = 0.15f; g->shakeMag = 5.f;
        g->impactT = IMPACT_TIME;   /* 護盾吸收撞擊：高對比撞擊幀 */
        return;
    }
    push_sfx(g, SFX_HIT);
    push_fx(g, FXP_DUST, g_dino.x, g_dino.y);
    g->shakeT = 0.4f; g->shakeMag = 10.f;
    g->state = STATE_GAMEOVER;
    audio_bgm_start(BGM_GAMEOVER);
    if (g->score > g->highScore) {
        g->highScore = g->score;
        game_save_highscore(g);
    }
    push_sfx(g, SFX_GAMEOVER);
}

/* ---- 蛋破裂结算 ---- */
static void on_egg_break(Game* g, Egg* e)
{
    e->cracked = true;
    e->crackT = 0;
    push_sfx(g, SFX_EGG_CRACK);
    float ex = e->x + e->w * 0.5f, ey = e->y - e->h * 0.5f;
    push_fx(g, FXP_CRACK, ex, ey);

    if (egg_roll_reward() == EGG_COSTUME) {
        dino_wear_random_costume(&g_dino);
        push_sfx(g, SFX_COSTUME);
        push_fx(g, FXP_CONFETTI, ex, ey);
    } else {
        dino_grow(&g_dino);
        push_sfx(g, SFX_ENERGY);
        push_fx(g, FXP_SPARK, ex, ey);
    }
    g->score += 50.f;
}

/* ---- 嘴部位置（火球生成點，與 draw_dino 頭部幾何一致） ---- */
static void dino_mouth(const Dino* d, float* mx, float* my)
{
    float s = d->scale;
    float cf = d->crouching ? 1.f : 0.f;
    float bodyCY = d->y - (30.f - 13.f * cf) * s;
    float headY = bodyCY - (16.f - 7.f * cf) * s + (d->diving ? 6.f * s : 0.f);
    float headX = d->x + (13.f + 8.f * cf) * s;
    *mx = headX + 15.f * s;
    *my = headY + 2.5f * s;
}

/* ---- 主更新 ---- */
bool game_update(Game* g, float dt)
{
    g->time += dt;

    /* 全域按鍵 */
    if (key_pressed(VK_ESCAPE)) return false;
    if (key_pressed('M')) audio_set_muted(!audio_is_muted());
    if (key_pressed('[')) {
        int v = audio_get_volume() - 1;
        if (v < 0) v = 0;
        audio_set_volume(v);
        save_settings();
    }
    if (key_pressed(']')) {
        int v = audio_get_volume() + 1;
        if (v > 10) v = 10;
        audio_set_volume(v);
        if (audio_is_muted()) audio_set_muted(false);  /* 調高音量自動解除靜音 */
        save_settings();
    }

    switch (g->state) {
    case STATE_TITLE:
        world_update(&g_world, dt, 120.f);
        particles_update(&g_parts, dt);
        if (key_pressed(VK_SPACE) || key_pressed('W') ||
            key_pressed(VK_UP) || key_pressed(VK_RETURN)) {
            game_reset(g);
            g->state = STATE_PLAYING;
            audio_bgm_start(BGM_GAMEPLAY);
        }
        break;

    case STATE_PAUSED:
        if (key_pressed('P') || key_pressed(VK_SPACE)) {
            g->state = STATE_PLAYING;
            audio_bgm_resume();
            push_sfx(g, SFX_RESUME);
        }
        break;

    case STATE_GAMEOVER:
        world_update(&g_world, dt, 0.f);
        particles_update(&g_parts, dt);
        if (g->shakeT > 0) g->shakeT -= dt;
        if (key_pressed(VK_SPACE) || key_pressed('R') ||
            key_pressed(VK_RETURN)) {
            game_reset(g);
            g->state = STATE_PLAYING;
            audio_bgm_start(BGM_GAMEPLAY);
        }
        break;

    case STATE_PLAYING:
    default: {
        if (key_pressed('P')) {
            g->state = STATE_PAUSED;
            audio_bgm_pause();
            push_sfx(g, SFX_PAUSE);
            break;
        }

        /* 速度：基础曲线 + 狂熱加成，平滑过渡 */
        float target = speed_at_meters(g->meters);
        if (g->fever) target *= FEVER_SPEED_MUL;
        g->speed += (target - g->speed) * clampf(dt * 2.5f, 0, 1);

        /* 狂熱計時 */
        if (g->fever) {
            g->feverTimer -= dt;
            if (g->feverTimer <= 0) {
                g->fever = false;
                audio_bgm_start(BGM_GAMEPLAY);   /* 換回遊玩曲 */
            }
        } else if (g->meters > 300.f && randf(0, 1) < dt * 0.02f) {
            g->fever = true;
            g->feverTimer = FEVER_DURATION;
            push_sfx(g, SFX_FEVER_START);
            push_fx(g, FXP_FEVER, g_dino.x, g_dino.y - 40);
            audio_bgm_start(BGM_GAMEPLAY_FEVER); /* Fever 變奏 */
        }

        /* 距离与得分 */
        g->distancePx += g->speed * dt;
        float prevMeters = g->meters;
        g->meters = g->distancePx * METERS_PER_PX;
        float scoreMul = g->fever ? 2.f : 1.f;
        if (g_dino.costume != COSTUME_NONE) scoreMul *= SCORE_MUL_COSTUME;
        g->score += (g->meters - prevMeters) * 10.f * scoreMul;

        /* 里程碑提示 */
        if ((float)g->nextMilestone <= g->meters) {
            push_sfx(g, SFX_MILESTONE);
            g->nextMilestone += 100;
        }

        /* 输入 → 恐龍 */
        if (key_pressed(VK_SPACE) || key_pressed(VK_UP) || key_pressed('W')) {
            bool wasGround = g_dino.onGround;
            if (dino_jump(&g_dino)) {
                if (wasGround && g_dino.springTimer > 0)
                    push_sfx(g, SFX_SUPER_JUMP);
                else if (wasGround)
                    push_sfx(g, SFX_JUMP);
                else
                    push_sfx(g, SFX_SUPER_JUMP);  /* 二段跳 */
                push_fx(g, FXP_DUST, g_dino.x, GROUND_Y);
            }
        }
        /* 地面↓蹲下矮身；空中↓俯衝 */
        bool downHeld = key_down(VK_DOWN) || key_down('S');
        if (g_dino.onGround) {
            dino_set_crouch(&g_dino, downHeld);
        } else {
            if (downHeld && !g_dino.diving) push_sfx(g, SFX_DIVE);
            dino_set_dive(&g_dino, downHeld);
        }

<<<<<<< HEAD
        bool wasOnGround = g_dino.onGround;
=======
        /* 噴火龍：X 鍵水平射出火球（發數有限） */
        if (key_pressed('X') && g_dino.fireShots > 0) {
            g_dino.fireShots--;
            float mx, my;
            dino_mouth(&g_dino, &mx, &my);
            fireballs_spawn(&g_fb, mx, my);
            push_sfx(g, SFX_FIRE_SHOT);
            push_fx(g, FXP_FIRE_BALL, mx, my);
        }

>>>>>>> origin/feat/fire-dino-powerup
        dino_update(&g_dino, dt, g->speed);
        if (!wasOnGround && g_dino.onGround) push_sfx(g, SFX_LAND);

        /* 世界与各系统推进 */
        world_update(&g_world, dt, g->speed);
        obstacles_maybe_spawn(&g_obs, dt, g->speed, g->meters);
        obstacles_update(&g_obs, dt, g->speed, g->meters);
        powerups_maybe_spawn(&g_pu, dt, g->speed, g->meters);
        powerups_update(&g_pu, dt, g->speed);
        eggs_maybe_spawn(&g_eggs, dt, g->speed, g->meters);
        eggs_update(&g_eggs, dt, g->speed);
        fireballs_update(&g_fb, dt, g->speed);
        particles_update(&g_parts, dt);

        /* 奔跑尘士（蹲下时脚步贴地、扬尘更密） */
        float dustRate = g_dino.crouching ? 20.f : 8.f;
        if (g_dino.onGround && randf(0, 1) < dt * dustRate)
            push_fx(g, FXP_DUST, g_dino.x - 12, GROUND_Y);

        /* --- 碰撞检测 --- */
        Rect dr = dino_rect(&g_dino);

        for (int i = 0; i < MAX_OBSTACLES; i++) {
            Obstacle* o = &g_obs.list[i];
            if (!o->active || o->smashed) continue;
            if (!rect_overlap(dr, obstacle_rect(o))) continue;

            bool big = g_dino.scale >= 1.99f;
            if (big && obstacle_smashable(o)) {
                o->smashed = true;
                o->smashT = 0;
                g->score += 25.f;
                push_sfx(g, SFX_HIT);       /* 碎裂声重用 */
                push_fx(g, FXP_SMASH, o->x + o->w * 0.5f, o->y - o->h * 0.5f);
                g->shakeT = 0.12f; g->shakeMag = 4.f;
            } else {
                on_hit(g);
            }
        }

        /* 火球 × 障礙物：炸毀（含翼龍）＋50 分 */
        for (int i = 0; i < MAX_FIREBALLS; i++) {
            Fireball* b = &g_fb.list[i];
            if (!b->active) continue;
            Rect br = fireball_rect(b);
            for (int j = 0; j < MAX_OBSTACLES; j++) {
                Obstacle* o = &g_obs.list[j];
                if (!o->active || o->smashed) continue;
                if (!rect_overlap(br, obstacle_rect(o))) continue;
                o->smashed = true;
                o->smashT = 0;
                b->active = false;
                g->score += SCORE_FIRE_KILL;
                push_sfx(g, SFX_FIRE_EXPLODE);
                push_fx(g, FXP_FIRE_EXPLODE,
                        o->x + o->w * 0.5f, o->y - o->h * 0.5f);
                g->shakeT = 0.1f; g->shakeMag = 3.f;
                break;
            }
        }

        for (int i = 0; i < MAX_POWERUPS; i++) {
            Powerup* p = &g_pu.list[i];
            if (!p->active || p->used) continue;
            if (!rect_overlap(dr, powerup_rect(p))) continue;
            p->used = true;
            p->useT = 0;
            switch (p->type) {
            case PU_SPRING_SHOES:
                dino_grant_spring_shoes(&g_dino);
                push_sfx(g, SFX_SPRING_PAD);
                push_fx(g, FXP_CONFETTI, p->x, p->y);
                break;
            case PU_SHIELD:
                dino_grant_shield(&g_dino);
                push_sfx(g, SFX_SHIELD);
                push_fx(g, FXP_SPARK, p->x, p->y);
                g->impactT = IMPACT_TIME;   /* 護盾獲得瞬間：高對比撞擊幀 */
                break;
            case PU_PAD:
                /* 弹簧垫：弹飞至高空 */
                g_dino.vy = SUPER_JUMP_VY * 1.25f;
                g_dino.onGround = false;
                g_dino.jumpsUsed = 1;
                push_sfx(g, SFX_SPRING_PAD);
                push_fx(g, FXP_DUST, p->x + 28, GROUND_Y);
                break;
            case PU_FIRE_DINO:
                /* 噴火龍：發數回滿、計時重置（可疊加其他道具） */
                dino_grant_fire(&g_dino);
                push_sfx(g, SFX_FIRE_PICKUP);
                push_fx(g, FXP_FIRE_BALL, p->x, p->y);
                break;
            default: break;
            }
        }

        for (int i = 0; i < MAX_EGGS; i++) {
            Egg* e = &g_eggs.list[i];
            if (!e->active || e->cracked) continue;
            if (!rect_overlap(dr, egg_rect(e))) continue;
            on_egg_break(g, e);
        }

        if (g->shakeT > 0) g->shakeT -= dt;
        if (g->impactT > 0) g->impactT -= dt;
        break;
    }
    }
    return true;
}

/* =========================================================
 *  繪製（邏輯層組裝各層物件；美术原语来自 sprites/render）
 * ========================================================= */
static void draw_hud(Game* g)
{
    char buf[64];

    /* 分数（右上） */
    sprintf(buf, "%08d", (int)g->score);
    r_text_shadow(SCREEN_W - 24, 20, buf, color_rgb(90, 90, 90),
                  color_rgba(255, 255, 255, 90), 26, 2);

    /* 高分（左上） */
    sprintf(buf, "HI %08d", (int)g->highScore);
    r_text_shadow(24, 20, buf, color_rgb(110, 110, 110),
                  color_rgba(255, 255, 255, 70), 18, 0);

    /* 距离 + 速度条 */
    sprintf(buf, "%.0fm", g->meters);
    r_text_shadow(24, 46, buf, color_rgb(130, 130, 130),
                  color_rgba(255, 255, 255, 60), 15, 0);

    float spd = (g->speed - BASE_SPEED) / (MAX_SPEED * FEVER_SPEED_MUL - BASE_SPEED);
    r_round_rect(24, 70, 120, 8, 4, color_rgba(0, 0, 0, 60));
    Color barCol = g->fever ? color_rgb(255, 120, 40)
                            : color_lerp(color_rgb(90, 200, 120), color_rgb(255, 190, 60), spd);
    r_round_rect(24, 70, 120 * clampf(spd, 0, 1), 8, 4, barCol);

    /* 状态计时图标区（左上第二行） */
    int ty = 92;
    if (g_dino.springTimer > 0) {
        sprintf(buf, "SPRING %.1fs", g_dino.springTimer);
        r_text(24, (float)ty, buf, color_rgb(255, 160, 50), 14, 0);
        ty += 18;
    }
    if (g_dino.costume != COSTUME_NONE) {
        static const char* names[] = { "", "PARTY HAT", "SCARF", "SUNGLASSES", "CROWN" };
        sprintf(buf, "%s  x1.5  %.0fs", names[g_dino.costume], g_dino.costumeTimer);
        r_text(24, (float)ty, buf, color_rgb(240, 100, 160), 14, 0);
        ty += 18;
    }
    if (g_dino.shieldActive) {
        r_text(24, (float)ty, "SHIELD", color_rgb(90, 200, 255), 14, 0);
<<<<<<< HEAD
    } else if (g_dino.shieldTimer > 0) {
        sprintf(buf, "SHIELD %.1fs", g_dino.shieldTimer);
        r_text(24, (float)ty, buf, color_rgb(90, 200, 255), 14, 0);
=======
        ty += 18;
    }
    if (g_dino.fireTimer > 0) {
        sprintf(buf, "FIRE x%d  %.1fs", g_dino.fireShots, g_dino.fireTimer);
        r_text(24, (float)ty, buf, color_rgb(255, 100, 40), 14, 0);
        ty += 18;
>>>>>>> origin/feat/fire-dino-powerup
    }
    if (g->fever) {
        sprintf(buf, "FEVER! x2 SCORE");
        float pulse = 0.7f + 0.3f * sinf(g->time * 12.f);
        r_text_shadow(SCREEN_W * 0.5f, 60, buf,
                      color_rgba(255, 120, 30, (uint8_t)(255 * pulse)),
                      color_rgba(255, 255, 255, 120), 30, 1);
    }
    if (audio_is_muted())
        r_text_shadow(SCREEN_W - 24, SCREEN_H - 30, "MUTED (M)",
                      color_rgba(120, 120, 120, 180), color_rgba(0, 0, 0, 0), 13, 2);

    /* 音量條（右下） */
    int vol = audio_get_volume();
    float vx = (float)SCREEN_W - 144, vy = (float)SCREEN_H - 50;
    r_round_rect(vx, vy, 120.f, 8.f, 4.f, color_rgba(0, 0, 0, 60));
    r_round_rect(vx, vy, 120.f * vol / 10.f, 8.f, 4.f,
                 vol > 0 ? color_rgb(90, 200, 120) : color_rgb(255, 80, 80));
    char volBuf[32];
    sprintf(volBuf, "VOL %d/10", vol);
    r_text_shadow((float)SCREEN_W - 24, vy - 18, volBuf,
                  color_rgb(120, 120, 120), color_rgba(0, 0, 0, 0), 13, 2);
}

static void draw_fever_lines(Game* g)
{
    /* 狂熱速度線 */
    for (int i = 0; i < 10; i++) {
        float seed = (float)i * 97.13f;
        float yy = fmodf(seed * 7.3f + g->time * 40.f * (1.f + i * 0.1f),
                         (float)SCREEN_H);
        float len = 90.f + (float)((i * 31) % 60);
        float xx = SCREEN_W - fmodf(g->time * (900.f + i * 60.f) + seed * 13.f,
                                    SCREEN_W + 200.f) + 100.f;
        r_capsule(xx, yy, xx + len, yy, 2.f, color_rgba(255, 200, 120, 90));
    }
}

void game_draw(Game* g)
{
    float shx = 0, shy = 0;
    if (g->shakeT > 0) {
        shx = randf(-g->shakeMag, g->shakeMag) * g->shakeT;
        shy = randf(-g->shakeMag, g->shakeMag) * g->shakeT;
    }
    render_begin(shx, shy);

    Color tint = world_ambient_tint(&g_world, color_rgba(0, 0, 0, 0)); /* 夜間物體微染（日夜×季節融合） */
    Color plantT = season_plant_tint(season_phase(g_world.seasonM));   /* 植物隨季節染色 */
    world_draw_background(&g_world);

    if (g->state == STATE_TITLE) {
        draw_title_dino(g->time);
        particles_draw(&g_parts);
        render_end();

        r_text_shadow(SCREEN_W * 0.5f, 150, "DINO  T-REX  RUN",
                      color_rgb(70, 60, 50), color_rgba(255, 255, 255, 140), 54, 1);
        float a = 0.6f + 0.4f * sinf(g->time * 4.f);
        r_text_shadow(SCREEN_W * 0.5f, 250, "PRESS  SPACE  TO  START",
                      color_rgba(90, 80, 70, (uint8_t)(255 * a)),
                      color_rgba(255, 255, 255, 100), 22, 1);
        r_text_shadow(SCREEN_W * 0.5f, 300,
<<<<<<< HEAD
                      "SPACE/UP: JUMP   DOWN: CROUCH/DIVE   P: PAUSE   M: MUTE   [ ]: VOLUME",
=======
                      "SPACE/UP: JUMP   DOWN: CROUCH/DIVE   X: FIRE   P: PAUSE   M: MUTE",
>>>>>>> origin/feat/fire-dino-powerup
                      color_rgba(110, 100, 90, 200),
                      color_rgba(255, 255, 255, 80), 15, 1);
        if (g->highScore > 0) {
            char buf[64];
            sprintf(buf, "HIGH SCORE  %08d", (int)g->highScore);
            r_text_shadow(SCREEN_W * 0.5f, 330, buf,
                          color_rgb(140, 120, 90),
                          color_rgba(255, 255, 255, 90), 18, 1);
        }
        return;
    }

    /* 物件层绘制顺序：道具/蛋 → 障碍 → 恐龙 → 粒子 */
    for (int i = 0; i < MAX_POWERUPS; i++)
        if (g_pu.list[i].active) draw_powerup(&g_pu.list[i], g->time);
    for (int i = 0; i < MAX_EGGS; i++)
        if (g_eggs.list[i].active && !g_eggs.list[i].cracked) draw_egg(&g_eggs.list[i]);
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        if (!g_obs.list[i].active) continue;
        /* 仙人掌/植物套季節色（春嫩綠、秋楓紅、冬霜白）；翼龍維持日夜微染 */
        Color ot = (g_obs.list[i].type == OB_PTEROSAU)
                 ? tint : color_lerp(tint, plantT, 0.75f);
        draw_obstacle(&g_obs.list[i], ot);
    }

<<<<<<< HEAD
    /* 護盾生效時：恐龍套用流動彩虹染色（mixt 以 0.35 疊加），
       障礙物維持原本微染不受影響 */
    Color dinoTint = tint;
    if (g_dino.shield)
        dinoTint = rainbow_at(g->time * 6.f);
    draw_dino(&g_dino, g->time, dinoTint);
=======
    draw_dino(&g_dino, g->time, tint);
    for (int i = 0; i < MAX_FIREBALLS; i++)
        if (g_fb.list[i].active) draw_fireball(&g_fb.list[i]);
>>>>>>> origin/feat/fire-dino-powerup
    particles_draw(&g_parts);
    if (g->fever) draw_fever_lines(g);

    /* 暂停/结算暗幕：属幀缓衝内容，须在 render_end 之前绘制 */
    if (g->state == STATE_PAUSED)
        r_rect(0, 0, SCREEN_W, SCREEN_H, color_rgba(0, 0, 0, 110));
    else if (g->state == STATE_GAMEOVER)
        r_rect(0, 0, SCREEN_W, SCREEN_H, color_rgba(20, 0, 0, 90));

    /* 撞擊幀：護盾觸發/吸收瞬間的高對比白閃 + 擴散衝擊環 */
    if (g->impactT > 0) {
        float k = g->impactT / IMPACT_TIME;   /* 1 → 0 */
        r_rect(0, 0, SCREEN_W, SCREEN_H,
               color_rgba(255, 255, 255, (uint8_t)(210 * k)));
        float rr = (1.f - k) * 420.f + 40.f;
        int seg = 24;
        for (int i = 0; i < seg; i++) {
            float a0 = (float)i / seg * 6.28318f;
            float a1 = (float)(i + 1) / seg * 6.28318f;
            r_capsule(g_dino.x + cosf(a0) * rr,
                      g_dino.y - 30 * g_dino.scale + sinf(a0) * rr,
                      g_dino.x + cosf(a1) * rr,
                      g_dino.y - 30 * g_dino.scale + sinf(a1) * rr,
                      3.f, color_rgba(255, 255, 255, (uint8_t)(170 * k)));
        }
    }

    render_end();

    /* ---- 覆盖层文字（GDI，须于 render_end 呈现后绘制） ---- */
    if (g->state == STATE_PLAYING || g->state == STATE_PAUSED ||
        g->state == STATE_GAMEOVER)
        draw_hud(g);

    if (g->state == STATE_PAUSED) {
        r_text_shadow(SCREEN_W * 0.5f, SCREEN_H * 0.4f, "PAUSED",
                      color_rgb(255, 255, 255), color_rgba(0, 0, 0, 160), 46, 1);
        r_text_shadow(SCREEN_W * 0.5f, SCREEN_H * 0.4f + 70,
                      "PRESS  P  TO  RESUME",
                      color_rgba(220, 220, 220, 200), color_rgba(0, 0, 0, 120), 18, 1);
    } else if (g->state == STATE_GAMEOVER) {
        r_text_shadow(SCREEN_W * 0.5f, SCREEN_H * 0.32f, "GAME  OVER",
                      color_rgb(255, 90, 70), color_rgba(0, 0, 0, 180), 52, 1);
        char buf[96];
        sprintf(buf, "SCORE  %d      DIST  %.0fm", (int)g->score, g->meters);
        r_text_shadow(SCREEN_W * 0.5f, SCREEN_H * 0.32f + 80, buf,
                      color_rgb(255, 240, 220), color_rgba(0, 0, 0, 160), 22, 1);
        if (g->score >= g->highScore && g->score > 0) {
            r_text_shadow(SCREEN_W * 0.5f, SCREEN_H * 0.32f + 115, "NEW  RECORD!",
                          color_rgb(255, 210, 80), color_rgba(0, 0, 0, 160), 20, 1);
        }
        float a = 0.6f + 0.4f * sinf(g->time * 4.f);
        r_text_shadow(SCREEN_W * 0.5f, SCREEN_H * 0.32f + 160,
                      "PRESS  SPACE  TO  RETRY",
                      color_rgba(255, 255, 255, (uint8_t)(255 * a)),
                      color_rgba(0, 0, 0, 120), 18, 1);
    }
}