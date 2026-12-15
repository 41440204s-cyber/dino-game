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

/* 在主迴圈每幀開頭呼叫：處理剩餘訊息（PumpMessage） */
void input_begin_frame(void);
/* 在主迴圈結尾呼叫 */
void input_end_frame(void);
/* 消耗完本幀的 key_pressed 後呼叫（固定時步：僅首個 step 讀按鍵） */
void input_clear_pressed(void);
/* 視窗關閉/WM_QUIT 後為 true，主迴圈應結束 */
bool input_quit_requested(void);

bool key_down(int vk);       /* 按住中 */
bool key_pressed(int vk);    /* 本幀剛按下 */
void poll_window(void);      /* 處理剩餘訊息（PumpMessage） */

#endif /* INPUT_H */