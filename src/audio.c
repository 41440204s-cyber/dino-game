/* audio.c — 程序化音效＋BGM：記憶體組裝 WAV，WinMM 播放
 *
 * 音效：22050Hz/16bit/mono，PlaySound 非同步。
 * BGM ：獨立 waveOut handle，WOM_DONE 回呼重新入列實現無縫循環，
 *       與 PlaySound 的 SFX 可同時發聲（Windows 混音）。
 * 音量：主音量統一縮放（BGM＋SFX），0–10 段，原始取樣保留以便還原。
 */
#include "audio.h"
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLE_RATE 22050
#define MAX_SYNTH_SAMPLES (SAMPLE_RATE * 2)    /* SFX 合成上限（2 秒） */
#define MAX_BGM_SAMPLES   (SAMPLE_RATE * 12)   /* BGM 合成上限（12 秒） */
#define SND_SLOTS 16
#define WAV_HDR 44   /* 標準 PCM WAV 頭長度 */

typedef struct {
    void*  mem;      /* WAV（標頭＋目前取樣） */
    DWORD  size;
    short* orig;     /* 原始取樣（音量 10 基準），由本結構持有 */
    int    nsamples;
} Snd;

static Snd   g_snd[SND_SLOTS];
static Snd   g_bgm[BGM_COUNT];
static bool  g_muted = false;
static bool  g_ready = false;
static int   g_volume = 10;

/* waveOut BGM 引擎狀態 */
static HWAVEOUT g_hWave = NULL;
static WAVEHDR  g_bgmHdr;
static bool     g_bgmPrepared = false;
static volatile bool g_bgmActive = false;
static bool     g_bgmPaused = false;     /* 遊戲暫停（waveOutPause） */
static bool     g_bgmMutePaused = false; /* 靜音導致的暫停 */
static BgmTrack g_curTrack = BGM_COUNT;

/* ---- WAV 封装 ---- */
static void put_u32(unsigned char* p, unsigned v)
{
    p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF;
    p[2] = (v >> 16) & 0xFF; p[3] = (v >> 24) & 0xFF;
}
static void put_u16(unsigned char* p, unsigned v)
{
    p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF;
}

/* ---- 合成緩衝区 ---- */
typedef struct {
    short* buf;
    int    cap, n;
} Synth;

static float env_decay(float t, float rate) { return expf(-t * rate); }

/* 带滑音的振荡器 */
static float osc(float phase, int kind)
{
    float p = phase - floorf(phase);
    switch (kind) {
    case 0: return sinf(p * 6.283185f);            /* sine */
    case 1: return p < 0.5f ? 1.f : -1.f;          /* square */
    case 2: return 4.f * fabsf(p - 0.5f) - 1.f;    /* saw */
    default: return p < 0.5f ? 2.f * p : 2.f * (1.f - p); /* tri */
    }
}

static void synth_tone(Synth* s, float dur, float f0, float f1,
                       float vol, int kind, float decay, float vibrato)
{
    int n = (int)(dur * SAMPLE_RATE);
    if (s->n + n > s->cap) n = s->cap - s->n;
    float phase = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SAMPLE_RATE;
        float f = f0 + (f1 - f0) * ((float)i / (float)n);
        phase += f / SAMPLE_RATE;
        if (vibrato > 0) phase += vibrato * sinf(t * 40.f) / 40.f;
        float a = env_decay(t, decay) * vol;
        float v = osc(phase, kind) * a;
        s->buf[s->n++] = (short)(v * 32767.f);
    }
}

static void synth_noise(Synth* s, float dur, float vol, float decay, float lp)
{
    int n = (int)(dur * SAMPLE_RATE);
    if (s->n + n > s->cap) n = s->cap - s->n;
    float last = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SAMPLE_RATE;
        float white = ((float)rand() / RAND_MAX) * 2.f - 1.f;
        last = last + lp * (white - last);          /* 低通 */
        float v = last * env_decay(t, decay) * vol;
        s->buf[s->n++] = (short)(v * 32767.f);
    }
}

/* ---- WAV 头 ----
 * 成功時轉讓 s->buf 所有權給 outOrig（音量縮放需保留原始取樣），
 * 呼叫端負責 free(*outOrig)。 */
static bool finish_wav(Synth* s, void** outMem, DWORD* outSize,
                       short** outOrig, int* outN)
{
    *outMem = NULL; *outSize = 0; *outOrig = NULL; *outN = 0;
    int dataBytes = s->n * 2;
    DWORD total = 44 + (DWORD)dataBytes;
    unsigned char* hdr = (unsigned char*)malloc(total);
    if (!hdr) { free(s->buf); return false; }
    memcpy(hdr, "RIFF", 4);
    put_u32(hdr + 4, total - 8);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    put_u32(hdr + 16, 16);
    put_u16(hdr + 20, 1);            /* PCM */
    put_u16(hdr + 22, 1);            /* mono */
    put_u32(hdr + 24, SAMPLE_RATE);
    put_u32(hdr + 28, SAMPLE_RATE * 2);
    put_u16(hdr + 32, 2);
    put_u16(hdr + 34, 16);
    memcpy(hdr + 36, "data", 4);
    put_u32(hdr + 40, (DWORD)dataBytes);
    memcpy(hdr + 44, s->buf, (size_t)dataBytes);
    *outMem = hdr;
    *outSize = total;
    *outOrig = s->buf;               /* 所有權轉讓，不在此 free */
    *outN = s->n;
    return true;
}

/* ---- SFX 合成 ---- */
static void build_sfx(SfxEvent ev, Snd* out)
{
    Synth sy;
    sy.cap = MAX_SYNTH_SAMPLES;
    sy.n = 0;
    sy.buf = (short*)malloc(sizeof(short) * (size_t)sy.cap);
    if (!sy.buf) { out->mem = NULL; out->size = 0; return; }

    switch (ev) {
    case SFX_JUMP:
        synth_tone(&sy, 0.16f, 300.f, 700.f, 0.5f, 0, 14.f, 0.f);
        break;
    case SFX_SUPER_JUMP:
        synth_tone(&sy, 0.30f, 260.f, 980.f, 0.5f, 0, 8.f, 0.f);
        synth_tone(&sy, 0.30f, 520.f, 1960.f, 0.18f, 3, 8.f, 0.f);
        break;
    case SFX_DIVE:
        synth_tone(&sy, 0.14f, 700.f, 220.f, 0.4f, 3, 16.f, 0.f);
        break;
    case SFX_SPRING_PAD:
        synth_tone(&sy, 0.35f, 180.f, 1400.f, 0.55f, 0, 6.f, 30.f);
        break;
    case SFX_EGG_CRACK:
        synth_noise(&sy, 0.10f, 0.7f, 30.f, 0.5f);
        synth_tone(&sy, 0.12f, 900.f, 300.f, 0.3f, 2, 20.f, 0.f);
        break;
    case SFX_COSTUME: {
        /* 上升琶音 C-E-G-C */
        static const float notes[] = { 523.f, 659.f, 784.f, 1047.f };
        for (int i = 0; i < 4; i++) {
            synth_tone(&sy, 0.11f, notes[i], notes[i], 0.42f, 0, 9.f, 0.f);
        }
        break;
    }
    case SFX_ENERGY:
        synth_tone(&sy, 0.34f, 220.f, 880.f, 0.5f, 1, 7.f, 0.f);
        synth_noise(&sy, 0.2f, 0.15f, 12.f, 0.2f);
        break;
    case SFX_SHIELD:
        synth_tone(&sy, 0.22f, 880.f, 880.f, 0.35f, 0, 10.f, 0.f);
        synth_tone(&sy, 0.22f, 1320.f, 1320.f, 0.22f, 0, 10.f, 0.f);
        break;
    case SFX_HIT:
        synth_noise(&sy, 0.3f, 0.8f, 10.f, 0.35f);
        synth_tone(&sy, 0.35f, 160.f, 60.f, 0.6f, 2, 8.f, 0.f);
        break;
    case SFX_FEVER_START:
        synth_tone(&sy, 0.5f, 400.f, 1200.f, 0.4f, 2, 5.f, 0.f);
        synth_tone(&sy, 0.5f, 600.f, 1800.f, 0.2f, 0, 5.f, 0.f);
        break;
    case SFX_MILESTONE:
        synth_tone(&sy, 0.09f, 1047.f, 1047.f, 0.35f, 0, 12.f, 0.f);
        synth_tone(&sy, 0.14f, 1568.f, 1568.f, 0.35f, 0, 9.f, 0.f);
        break;
    case SFX_GAMEOVER:
        synth_tone(&sy, 0.25f, 440.f, 430.f, 0.45f, 0, 6.f, 0.f);
        synth_tone(&sy, 0.25f, 330.f, 320.f, 0.45f, 0, 6.f, 0.f);
        synth_tone(&sy, 0.5f, 220.f, 110.f, 0.5f, 0, 4.f, 0.f);
        break;
<<<<<<< HEAD
    case SFX_LAND:
        /* 落地：短促低音悶響＋塵土噪音 */
        synth_tone(&sy, 0.09f, 180.f, 90.f, 0.45f, 0, 22.f, 0.f);
        synth_noise(&sy, 0.07f, 0.25f, 35.f, 0.3f);
        break;
    case SFX_PAUSE:
        /* 暫停：下行兩音 */
        synth_tone(&sy, 0.10f, 660.f, 660.f, 0.35f, 0, 10.f, 0.f);
        synth_tone(&sy, 0.14f, 440.f, 440.f, 0.35f, 0, 8.f, 0.f);
        break;
    case SFX_RESUME:
        /* 恢復：上行兩音 */
        synth_tone(&sy, 0.10f, 440.f, 440.f, 0.35f, 0, 10.f, 0.f);
        synth_tone(&sy, 0.14f, 660.f, 660.f, 0.35f, 0, 8.f, 0.f);
=======
    case SFX_FIRE_PICKUP: {
        /* 上升音階 C-E-G，帶火苗感 */
        static const float notes[] = { 523.f, 659.f, 784.f };
        for (int i = 0; i < 3; i++)
            synth_tone(&sy, 0.10f, notes[i], notes[i] * 1.02f, 0.4f, 0, 10.f, 0.f);
        synth_noise(&sy, 0.12f, 0.12f, 18.f, 0.3f);
        break;
    }
    case SFX_FIRE_SHOT:
        /* whoosh（低通Noise）＋低頻砰 */
        synth_noise(&sy, 0.18f, 0.45f, 14.f, 0.25f);
        synth_tone(&sy, 0.16f, 220.f, 90.f, 0.5f, 2, 12.f, 0.f);
        break;
    case SFX_FIRE_EXPLODE:
        /* 爆炸：Noise 低通＋下墜音 */
        synth_noise(&sy, 0.35f, 0.8f, 8.f, 0.2f);
        synth_tone(&sy, 0.3f, 300.f, 60.f, 0.55f, 2, 7.f, 0.f);
>>>>>>> origin/feat/fire-dino-powerup
        break;
    default:
        synth_tone(&sy, 0.1f, 440.f, 440.f, 0.3f, 0, 12.f, 0.f);
        break;
    }
    finish_wav(&sy, &out->mem, &out->size, &out->orig, &out->nsamples);
}

/* ---- BGM 合成 ---- */
/* 音名 → 頻率（Hz） */
#define N_F2   87.31f
#define N_G2   98.00f
#define N_A2   110.00f
#define N_C3   130.81f
#define N_D3   146.83f
#define N_E3   164.81f
#define N_F3   174.61f
#define N_G3   196.00f
#define N_A3   220.00f
#define N_C4   261.63f
#define N_D4   293.66f
#define N_E4   329.63f
#define N_G4   392.00f
#define N_A4   440.00f
#define N_C5   523.25f
#define N_D5   587.33f
#define N_E5   659.26f
#define N_F5   698.46f
#define N_G5   783.99f
#define N_A5   880.00f
#define N_B5   987.77f
#define N_C6   1046.50f
#define N_D6   1174.66f

typedef struct {
    const float* mel;    /* 旋律頻率序列（0 = 休止） */
    const float* bass;   /* 低音序列 */
    int    steps;
    float  stepDur;      /* 每步秒數 */
    float  melVol, bassVol;
    int    melKind, bassKind;
    float  melMul;       /* 旋律頻率倍率（Fever 變奏用） */
    float  decay;        /* 包络衰減率 */
} BgmPattern;

/* 標題：A 小調、平緩 8 秒 */
static const float kTitleMel[] = {
    N_A4, 0, N_C5, 0, N_E5, 0, N_D5, N_C5,
    N_D5, 0, N_E5, 0, N_G5, 0, N_E5, N_D5,
    N_C5, 0, N_E5, 0, N_A5, 0, N_G5, N_E5,
    N_D5, 0, N_C5, 0, N_A4, 0, 0, 0
};
static const float kTitleBass[] = {
    N_A2, 0, N_A2, 0, N_F2, 0, N_F2, 0,
    N_C3, 0, N_C3, 0, N_G2, 0, N_G2, 0,
    N_A2, 0, N_A2, 0, N_F2, 0, N_F2, 0,
    N_C3, 0, N_C3, 0, N_G2, 0, N_G2, 0
};

/* 遊玩：輕快 10 秒 */
static const float kPlayMel[] = {
    N_C5, N_E5, N_G5, N_E5, N_A5, N_G5, N_E5, N_C5,
    N_D5, N_F5, N_A5, N_F5, N_G5, N_B5, N_D6, N_B5,
    N_C5, N_E5, N_G5, N_E5, N_A5, N_G5, N_E5, N_C5,
    N_D5, N_E5, N_F5, N_G5, N_A5, 0,    N_G5, N_E5,
    N_E5, N_D5, N_C5, N_D5, N_E5, N_G5, N_A5, N_C6,
    N_A5, 0,    N_E5, 0,    N_G5, N_A5, N_B5, N_C6,
    N_D6, N_C6, N_B5, N_A5, N_G5, 0,    N_E5, 0
};
static const float kPlayBass[] = {
    N_C3, N_C3, N_G2, N_G2, N_A2, N_A2, N_F2, N_F2,
    N_C3, N_C3, N_G2, N_G2, N_A2, N_A2, N_F2, N_F2,
    N_C3, N_C3, N_G2, N_G2, N_A2, N_A2, N_F2, N_F2,
    N_C3, N_C3, N_G2, N_G2, N_A2, N_A2, N_G2, N_G2
};

/* GAMEOVER：緩慢下行 6.4 秒 */
static const float kOverMel[] = {
    N_E5, 0, N_C5, 0, N_A4, 0, N_G4, 0,
    N_E4, 0, N_D4, 0, N_C4, 0, 0, 0
};
static const float kOverBass[] = {
    N_A2, 0, 0, 0, N_F2, 0, 0, 0,
    N_C3, 0, 0, 0, N_G2, 0, 0, 0
};

static const BgmPattern g_patterns[BGM_COUNT] = {
    /* TITLE */
    { kTitleMel, kTitleBass, 32, 0.25f, 0.20f, 0.15f, 0, 3, 1.0f, 5.0f },
    /* GAMEPLAY */
    { kPlayMel,  kPlayBass,  56, 0.18f, 0.20f, 0.15f, 0, 3, 1.0f, 6.0f },
    /* GAMEPLAY_FEVER：提速＋旋律高八度變奏 */
    { kPlayMel,  kPlayBass,  56, 0.13f, 0.22f, 0.16f, 1, 3, 2.0f, 8.0f },
    /* GAMEOVER */
    { kOverMel,  kOverBass,  16, 0.40f, 0.20f, 0.15f, 0, 3, 1.0f, 3.0f },
};

/* 將一個音符寫入 dest（不足補 0，確保步進對齊） */
static void append_note(Synth* dest, float dur, float f, float vol,
                        int kind, float decay)
{
    int want = (int)(dur * SAMPLE_RATE);
    if (dest->n + want > dest->cap) want = dest->cap - dest->n;
    if (want <= 0) return;
    Synth seg;
    seg.cap = want;
    seg.n = 0;
    seg.buf = (short*)malloc(sizeof(short) * (size_t)want);
    if (seg.buf && f > 0)
        synth_tone(&seg, dur, f, f, vol, kind, decay, 0.f);
    for (int i = 0; i < want; i++)
        dest->buf[dest->n++] = seg.buf ? ((i < seg.n) ? seg.buf[i] : 0) : 0;
    free(seg.buf);
}

static void build_bgm(BgmTrack t, Snd* out)
{
    out->mem = NULL; out->size = 0; out->orig = NULL; out->nsamples = 0;
    const BgmPattern* p = &g_patterns[t];
    Synth mel, bass;
    mel.cap = bass.cap = MAX_BGM_SAMPLES;
    mel.n = bass.n = 0;
    mel.buf  = (short*)malloc(sizeof(short) * (size_t)MAX_BGM_SAMPLES);
    bass.buf = (short*)malloc(sizeof(short) * (size_t)MAX_BGM_SAMPLES);
    if (!mel.buf || !bass.buf) { free(mel.buf); free(bass.buf); return; }

    for (int i = 0; i < p->steps; i++) {
        append_note(&mel,  p->stepDur, p->mel[i] * p->melMul,
                    p->melVol, p->melKind, p->decay);
        append_note(&bass, p->stepDur, p->bass[i],
                    p->bassVol, p->bassKind, p->decay * 0.6f);
    }
    int n = mel.n < bass.n ? mel.n : bass.n;
    /* 混合＋尾端淡出至 0，確保無縫循環 */
    int fade = (int)(0.18f * SAMPLE_RATE);
    for (int i = 0; i < n; i++) {
        float v = (float)mel.buf[i] + (float)bass.buf[i];
        int fromEnd = n - i;
        if (fromEnd < fade) v *= (float)fromEnd / (float)fade;
        if (v > 32767.f)  v = 32767.f;
        if (v < -32768.f) v = -32768.f;
        mel.buf[i] = (short)v;
    }
    mel.n = n;
    free(bass.buf);
    finish_wav(&mel, &out->mem, &out->size, &out->orig, &out->nsamples);
}

/* ---- 主音量（前向宣告，audio_bgm_start 延遲載入時需使用） ---- */
static void apply_volume_to(Snd* s, int vol);

/* ---- waveOut BGM 引擎 ---- */
/* WOM_DONE 回呼：重新入列實現無縫循環 */
static void CALLBACK bgm_done(HWAVEOUT h, UINT msg, DWORD_PTR inst,
                              DWORD_PTR p1, DWORD_PTR p2)
{
    (void)inst; (void)p1; (void)p2;
    if (msg != WOM_DONE || !g_bgmActive) return;
    if ((g_bgmHdr.dwFlags & WHDR_DONE) == 0) return;
    if (waveOutUnprepareHeader(h, &g_bgmHdr, sizeof(g_bgmHdr)) != MMSYSERR_NOERROR)
        return;
    if (waveOutPrepareHeader(h, &g_bgmHdr, sizeof(g_bgmHdr)) == MMSYSERR_NOERROR &&
        waveOutWrite(h, &g_bgmHdr, sizeof(g_bgmHdr)) == MMSYSERR_NOERROR)
        return;
    g_bgmActive = false;
}

/* 停止目前播放並解除 header（換曲/停止用） */
static void bgm_kill(void)
{
    if (!g_hWave) return;
    g_bgmActive = false;
    waveOutReset(g_hWave);
    if (g_bgmPrepared) {
        waveOutUnprepareHeader(g_hWave, &g_bgmHdr, sizeof(g_bgmHdr));
        g_bgmPrepared = false;
    }
    g_bgmPaused = false;
    g_bgmMutePaused = false;
}

/* 依「遊戲暫停／靜音」狀態同步裝置播放與否 */
static void bgm_sync(void)
{
    if (!g_hWave || !g_bgmActive) return;
    bool wantPause = g_bgmPaused || g_muted;
    if (wantPause && !g_bgmMutePaused) {
        if (waveOutPause(g_hWave) == MMSYSERR_NOERROR) g_bgmMutePaused = true;
    } else if (!wantPause && g_bgmMutePaused) {
        if (waveOutRestart(g_hWave) == MMSYSERR_NOERROR) g_bgmMutePaused = false;
    }
}

void audio_bgm_start(BgmTrack t)
{
    if (!g_ready || t >= BGM_COUNT) return;
    if (t == g_curTrack && g_bgmActive) return;   /* 同曲已在播，不重啟 */
    if (g_muted) { g_curTrack = t; return; }      /* 靜音中只記錄目標曲 */
    if (!g_hWave) return;
    if (!g_bgm[t].mem) {                          /* 延遲載入＋套用目前音量 */
        build_bgm(t, &g_bgm[t]);
        apply_volume_to(&g_bgm[t], g_volume);
    }
    if (!g_bgm[t].mem) return;
    bgm_kill();
    g_curTrack = t;
    memset(&g_bgmHdr, 0, sizeof(g_bgmHdr));
    g_bgmHdr.lpData = (LPSTR)((unsigned char*)g_bgm[t].mem + WAV_HDR);
    g_bgmHdr.dwBufferLength = g_bgm[t].size - WAV_HDR;
    if (waveOutPrepareHeader(g_hWave, &g_bgmHdr, sizeof(g_bgmHdr)) != MMSYSERR_NOERROR)
        return;
    g_bgmPrepared = true;
    if (waveOutWrite(g_hWave, &g_bgmHdr, sizeof(g_bgmHdr)) != MMSYSERR_NOERROR) {
        waveOutUnprepareHeader(g_hWave, &g_bgmHdr, sizeof(g_bgmHdr));
        g_bgmPrepared = false;
        return;
    }
    g_bgmActive = true;
}

void audio_bgm_stop(void)
{
    bgm_kill();
    g_curTrack = BGM_COUNT;
}

void audio_bgm_pause(void)
{
    g_bgmPaused = true;
    bgm_sync();
}

void audio_bgm_resume(void)
{
    g_bgmPaused = false;
    bgm_sync();   /* 靜音中維持暫停，解除靜音時自動恢復 */
}

/* ---- 主音量 ---- */
static void apply_volume_to(Snd* s, int vol)
{
    if (!s->mem || !s->orig) return;
    short* data = (short*)((unsigned char*)s->mem + WAV_HDR);
    for (int i = 0; i < s->nsamples; i++)
        data[i] = (short)((int)s->orig[i] * vol / 10);
}

void audio_set_volume(int vol)
{
    if (vol < 0) vol = 0;
    if (vol > 10) vol = 10;
    if (vol == g_volume) return;
    g_volume = vol;
    for (int i = 0; i < SND_SLOTS; i++)
        apply_volume_to(&g_snd[i], vol);
    for (int i = 0; i < BGM_COUNT; i++)
        apply_volume_to(&g_bgm[i], vol);
    /* BGM 正在播放：重啟立即生效 */
    if (g_hWave && g_bgmActive && !g_bgmPaused && !g_muted) {
        waveOutReset(g_hWave);
        if (g_bgmPrepared) {
            waveOutUnprepareHeader(g_hWave, &g_bgmHdr, sizeof(g_bgmHdr));
            g_bgmPrepared = false;
        }
        if (waveOutPrepareHeader(g_hWave, &g_bgmHdr, sizeof(g_bgmHdr)) == MMSYSERR_NOERROR) {
            g_bgmPrepared = true;
            if (waveOutWrite(g_hWave, &g_bgmHdr, sizeof(g_bgmHdr)) != MMSYSERR_NOERROR)
                g_bgmActive = false;
        }
    }
}

int audio_get_volume(void) { return g_volume; }

/* ---- 生命週期 ---- */
bool audio_init(void)
{
    if (g_ready) return true;
    memset(g_snd, 0, sizeof(g_snd));
    for (int i = 0; i < SND_SLOTS; i++) {
        build_sfx((SfxEvent)i, &g_snd[i]);
        apply_volume_to(&g_snd[i], g_volume);
    }
    memset(g_bgm, 0, sizeof(g_bgm));
    g_curTrack = BGM_COUNT;
    /* 開啟 waveOut（BGM 為選用；失敗僅無 BGM，不阻斷遊戲） */
    WAVEFORMATEX fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = SAMPLE_RATE;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = SAMPLE_RATE * 2;
    if (waveOutOpen(&g_hWave, WAVE_MAPPER, &fmt,
                    (DWORD_PTR)bgm_done, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR)
        g_hWave = NULL;
    g_ready = true;
    return true;
}

void audio_shutdown(void)
{
    bgm_kill();
    if (g_hWave) { waveOutClose(g_hWave); g_hWave = NULL; }
    for (int i = 0; i < SND_SLOTS; i++) {
        free(g_snd[i].mem);
        free(g_snd[i].orig);
        g_snd[i].mem = NULL;
        g_snd[i].orig = NULL;
    }
    for (int i = 0; i < BGM_COUNT; i++) {
        free(g_bgm[i].mem);
        free(g_bgm[i].orig);
        g_bgm[i].mem = NULL;
        g_bgm[i].orig = NULL;
    }
    g_ready = false;
}

void audio_play(SfxEvent ev)
{
    if (g_muted || !g_ready) return;
    int i = (int)ev;
    if (i < 0 || i >= SND_SLOTS || !g_snd[i].mem) return;
    PlaySoundA((CHAR*)g_snd[i].mem, NULL,
               SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

void audio_set_muted(bool muted)
{
    if (muted == g_muted) return;
    g_muted = muted;
    if (muted) {
        bgm_sync();
    } else {
        bgm_sync();
        /* 靜音期間記錄的目標曲：解除靜音後自動播放 */
        if (!g_bgmActive && g_curTrack != BGM_COUNT)
            audio_bgm_start(g_curTrack);
    }
}

bool audio_is_muted(void) { return g_muted; }