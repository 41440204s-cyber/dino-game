/* input.c — Win32 視窗與鍵盤輸入 */
#include "input.h"
#include <string.h>

static HWND     g_hwnd = NULL;
static InputState g_st;

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
        int vk = (int)wp;
        if (vk < KEY_COUNT) {
            if (!g_st.down[vk]) g_st.pressed[vk] = true; /* 忽略系統連發 */
            g_st.down[vk] = true;
        }
        return 0;
    }
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        int vk = (int)wp;
        if (vk < KEY_COUNT) g_st.down[vk] = false;
        return 0;
    }
    case WM_CLOSE:
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

HWND input_init(const char* title, int w, int h)
{
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = GetModuleHandleW(NULL);
    wc.lpszClassName = L"DinoTrexRunWindowClass";
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    if (!RegisterClassW(&wc)) return NULL;

    RECT rc = { 0, 0, w, h };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    wchar_t wtitle[128];
    MultiByteToWideChar(CP_UTF8, 0, title, -1, wtitle, 128);
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, wtitle,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, wc.hInstance, NULL);
    if (!g_hwnd) return NULL;
    ShowWindow(g_hwnd, SW_SHOW);
    return g_hwnd;
}

void input_shutdown(void)
{
    if (g_hwnd) { DestroyWindow(g_hwnd); g_hwnd = NULL; }
    UnregisterClassW(L"DinoTrexRunWindowClass", GetModuleHandleW(NULL));
}

HWND input_hwnd(void) { return g_hwnd; }

void poll_window(void)
{
    MSG m;
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT) { PostQuitMessage(0); }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

void input_begin_frame(void) { poll_window(); }

void input_end_frame(void)
{
    memset(g_st.pressed, 0, sizeof(g_st.pressed));
}

bool key_down(int vk)    { return vk < KEY_COUNT && g_st.down[vk]; }
bool key_pressed(int vk) { return vk < KEY_COUNT && g_st.pressed[vk]; }