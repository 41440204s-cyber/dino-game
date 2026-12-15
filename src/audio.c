/* audio.c — 程序化音效：于記憶體組裝 WAV，WinMM PlaySound 播放
 *
 * 每顆音效為 22050Hz / 16bit / 單聲道，參數合成：
 *   正弦/三角波＋指數衰减包络＋滑音，無任何外部素材。
 */
#include "audio.h"
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLE_RATE 22050

typedef struct {
    void*  mem;      /* 整段 WAV 記憶體 */
    DWORD  size;
} Snd;

static Snd   g_snd[16];
static bool  g_muted = false;
static bool  g_ready = false;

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

/* ---- WAV 头 ---- */
static void finish_wav(Synth* s, void** outMem, DWORD* outSize)
{
    int dataBytes = s->n * 2;
    DWORD total = 44 + (DWORD)dataBytes;
    unsigned char* hdr = (unsigned char*)malloc(total);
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
    free(s->buf);
}

#define MAX_SYNTH_SAMPLES (SAMPLE_RATE * 2)

static void build(SfxEvent ev, Snd* out)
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
            Synth seg = sy; /* 复制目前长度做连续段落 */
            (void)seg;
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
        break;
    default:
        synth_tone(&sy, 0.1f, 440.f, 440.f, 0.3f, 0, 12.f, 0.f);
        break;
    }
    finish_wav(&sy, &out->mem, &out->size);
}

/* SfxEvent → 索引（1:1，保留 default 兼容） */
static int ev_index(SfxEvent ev) { return (int)ev; }
#define SND_SLOTS 16

bool audio_init(void)
{
    if (g_ready) return true;
    memset(g_snd, 0, sizeof(g_snd));
    for (int i = 0; i < SND_SLOTS; i++)
        build((SfxEvent)i, &g_snd[i]);
    g_ready = true;
    return true;
}

void audio_shutdown(void)
{
    for (int i = 0; i < SND_SLOTS; i++) {
        free(g_snd[i].mem);
        g_snd[i].mem = NULL;
    }
    g_ready = false;
}

void audio_play(SfxEvent ev)
{
    if (g_muted || !g_ready) return;
    int i = ev_index(ev);
    if (i < 0 || i >= SND_SLOTS || !g_snd[i].mem) return;
    PlaySoundA((CHAR*)g_snd[i].mem, NULL,
               SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

void audio_set_muted(bool muted) { g_muted = muted; }
bool audio_is_muted(void) { return g_muted; }