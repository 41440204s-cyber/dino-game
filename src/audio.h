/* audio.h — 美術/音效層：程序化音效（記憶體 WAV + WinMM） */
#ifndef AUDIO_H
#define AUDIO_H

#include "game.h"   /* SfxEvent */

bool audio_init(void);
void audio_shutdown(void);
void audio_play(SfxEvent ev);          /* 非同步播放音效 */
void audio_set_muted(bool muted);
bool audio_is_muted(void);

#endif /* AUDIO_H */