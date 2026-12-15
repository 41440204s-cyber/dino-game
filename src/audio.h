/* audio.h — 美術/音效層：程序化音效（記憶體 WAV + WinMM）＋ BGM 循環播放＋主音量 */
#ifndef AUDIO_H
#define AUDIO_H

#include "game.h"   /* SfxEvent */

/* ===== BGM 曲目 ===== */
typedef enum {
    BGM_TITLE,
    BGM_GAMEPLAY,
    BGM_GAMEPLAY_FEVER,
    BGM_GAMEOVER,
    BGM_COUNT
} BgmTrack;

bool audio_init(void);
void audio_shutdown(void);
void audio_play(SfxEvent ev);          /* 非同步播放音效 */
void audio_set_muted(bool muted);
bool audio_is_muted(void);

/* ===== BGM（獨立 waveOut handle，與 SFX 可同時發聲） ===== */
void audio_bgm_start(BgmTrack t);      /* 換曲並從頭播放；同曲已載入則不重啟 */
void audio_bgm_stop(void);
void audio_bgm_pause(void);
void audio_bgm_resume(void);           /* 靜音中呼叫無效（保持暫停） */

/* ===== 主音量（BGM 與 SFX 統一縮放） ===== */
void audio_set_volume(int vol);        /* 0–10；變更時立即生效 */
int  audio_get_volume(void);

#endif /* AUDIO_H */