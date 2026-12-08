/* main.c — 程式進入點：输入 → 邏輯 → 渲染/音效 的接線與主迴圈 */
#include "game.h"
#include "input.h"
#include "render.h"
#include "audio.h"
#include <time.h>

#define FIXED_DT    (1.f / 120.f)   /* 邏輯固定時步 */
#define MAX_STEPS   8               /* 每幀最多補算步數（防止死亡螺旋） */
#define MAX_FRAME_T 0.1f            /* 幀時間上限（切分/除錯停頓） */

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow)
{
    (void)hInst; (void)hPrev; (void)lpCmd; (void)nShow;

    /* --- 初始化各層 --- */
    if (!input_init("Dino T-Rex Run", SCREEN_W, SCREEN_H)) return 1;
    if (!render_init(input_hwnd(), SCREEN_W, SCREEN_H)) {
        input_shutdown();
        return 1;
    }
    audio_init();   /* 音效為選用：失敗不阻斷遊戲 */

    srand((unsigned)time(NULL));
    timeBeginPeriod(1);   /* Sleep(1) 解析度 */

    Game game;
    game_init(&game);

    /* --- 計時器 --- */
    LARGE_INTEGER prev, now, freq;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);
    float accum = 0.f;

    bool running = true;
    while (running && !input_quit_requested()) {
        input_begin_frame();   /* 處理訊息（含 WM_CLOSE/WM_QUIT） */

        QueryPerformanceCounter(&now);
        float frameT = (float)(now.QuadPart - prev.QuadPart) / (float)freq.QuadPart;
        prev = now;
        if (frameT > MAX_FRAME_T) frameT = MAX_FRAME_T;
        accum += frameT;

        /* 固定時步更新；按鍵事件僅由首个 step 消費 */
        int  steps = 0;
        bool first = true;
        while (accum >= FIXED_DT && steps < MAX_STEPS) {
            if (!first) input_clear_pressed();
            if (!game_update(&game, FIXED_DT)) { running = false; break; }
            first = false;
            accum -= FIXED_DT;
            steps++;
        }
        if (steps >= MAX_STEPS) accum = 0.f;   /* 補算上限：丟棄積壓時間 */

        /* 事件派發：邏輯層 → 音效 / 粒子 */
        game_drain_sfx(&game);
        game_drain_fx(&game);

        game_draw(&game);
        input_end_frame();
        Sleep(1);
    }

    /* --- 清理 --- */
    timeEndPeriod(1);
    audio_shutdown();
    render_shutdown();
    input_shutdown();
    return 0;
}