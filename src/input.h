/* input.h — 視窗建立與鍵盤輸入抽象（邏輯層基礎設施） */
#ifndef INPUT_H
#define INPUT_H

#include <windows.h>
#include <stdbool.h>

#define KEY_COUNT 256
typedef struct {
    bool down[KEY_COUNT];   /* 本幀狀態 */
    bool pressed[KEY_COUNT];/* 本幀剛按下 */
} InputState;

/* 建立視窗並初始化輸入；失敗回傳 NULL */
HWND input_init(const char* title, int w, int h);
void input_shutdown(void);
HWND input_hwnd(void);

/* 在主迴圈每幀開頭呼叫：取得快照後清除 pressed */
void input_begin_frame(void);
/* 在主迴圈結尾呼叫：把 currently-down 狀態搬入 next（按鍵重複由 WM_KEYDOWN 處理） */
void input_end_frame(void);

bool key_down(int vk);       /* 按住中 */
bool key_pressed(int vk);    /* 本幀剛按下 */
void poll_window(void);      /* 處理剩餘訊息（PumpMessage） */

#endif /* INPUT_H */