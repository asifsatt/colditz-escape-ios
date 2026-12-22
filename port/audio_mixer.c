/*
 *  Colditz Escape - Rewritten Engine for "Escape From Colditz"
 *  Embedded/iOS port layer, derived from work copyright (C) 2008-2025 Aperture Software
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3 of the License, or
 *  (at your option) any later version. See docs/licenses/GPL/LICENSE.txt.
 *  It comes with ABSOLUTELY NO WARRANTY.
 *
 *  audio_mixer.c: audio backend that mixes the engine's voices for the host to play
 */
#include <string.h>
#if defined(__wasm__)
/* A web page runs the engine and the mixer on the same thread */
#define pthread_mutex_lock(m)   ((void)0)
#define pthread_mutex_unlock(m) ((void)0)
#else
#include <pthread.h>
#endif
#include "../audio_backend.h"
#include "colditz_embed.h"
#include "embed_internal.h"

#define NB_VOICES   4
#define CHUNK       256

typedef struct
{
    bool        set_up, playing, stereo;
    unsigned    bits;
    uint32_t    step;               /* 16.16 source samples per output sample */
    uint32_t    pos;                /* 16.16 position */
    float       volume;
    /* one shot samples */
    const void* data;
    uint32_t    length;             /* in samples */
    /* streamed voices */
    audio_backend_voice_callback_t callback;
    void*       pdata;
    int16_t     last;
} s_voice;

static s_voice voice[NB_VOICES];
#if !defined(__wasm__)
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
#endif
static bool muted = false;

static inline bool valid(int v) { return (v >= 0) && (v < NB_VOICES); }

void embed_set_mute(bool mute)
{
    pthread_mutex_lock(&lock);
    muted = mute;
    pthread_mutex_unlock(&lock);
}

bool audio_backend_init(void) { return true; }

bool audio_backend_release(void)
{
    pthread_mutex_lock(&lock);
    memset(voice, 0, sizeof(voice));
    pthread_mutex_unlock(&lock);
    return true;
}

static bool setup(int v, const s_voice* s, unsigned int frequency)
{
    if (!valid(v) || (s->bits != 8 && s->bits != 16) || frequency == 0)
        return false;
    pthread_mutex_lock(&lock);
    voice[v] = *s;
    voice[v].set_up = true;
    voice[v].volume = 1.0f;
    voice[v].step = (uint32_t)(((uint64_t)frequency << 16) / CE_SAMPLE_RATE);
    pthread_mutex_unlock(&lock);
    return true;
}

bool audio_backend_set_voice(int v, void* data, int size, unsigned int frequency,
                             unsigned int bits_per_sample, bool stereo)
{
    s_voice s = { 0 };
    s.bits = bits_per_sample;
    s.stereo = stereo;
    s.data = data;
    s.length = (uint32_t)size / (bits_per_sample/8) / (stereo ? 2 : 1);
    /* positions are 16.16 */
    if (s.length > 0xFFFF)
        s.length = 0xFFFF;
    return !stereo && setup(v, &s, frequency);
}

bool audio_backend_set_voice_callback(int v, audio_backend_voice_callback_t callback, void* pdata,
                                      unsigned int frequency, unsigned int bits_per_sample, bool stereo)
{
    s_voice s = { 0 };
    s.bits = bits_per_sample;
    s.stereo = stereo;
    s.callback = callback;
    s.pdata = pdata;
    /* The engine streams music as 16 bit stereo at the output rate, and loops as 8 bit mono */
    if (stereo ? (bits_per_sample != 16 || frequency != CE_SAMPLE_RATE) : (bits_per_sample != 8))
        return false;
    return setup(v, &s, frequency);
}

static bool set_playing(int v, bool playing)
{
    bool ok;
    if (!valid(v))
        return false;
    pthread_mutex_lock(&lock);
    ok = playing ? voice[v].set_up : voice[v].playing;
    if (ok)
        voice[v].playing = playing;
    pthread_mutex_unlock(&lock);
    return ok;
}

bool audio_backend_start_voice(int v) { return set_playing(v, true); }
bool audio_backend_stop_voice(int v)  { return set_playing(v, false); }

bool audio_backend_set_voice_volume(int v, float volume)
{
    if (!valid(v))
        return false;
    pthread_mutex_lock(&lock);
    voice[v].volume = volume;
    pthread_mutex_unlock(&lock);
    return true;
}

bool audio_backend_release_voice(int v)
{
    if (!valid(v))
        return false;
    pthread_mutex_lock(&lock);
    memset(&voice[v], 0, sizeof(voice[v]));
    pthread_mutex_unlock(&lock);
    return true;
}

static inline int sample_at(const s_voice* s, uint32_t i)
{
    if (i >= s->length)
        return 0;
    return (s->bits == 8) ? (((const uint8_t*)s->data)[i] - 0x80) * 256 : ((const int16_t*)s->data)[i];
}

static void mix_voice(s_voice* s, float* mix, unsigned int n)
{
    unsigned int i;
    if (s->callback != NULL && s->stereo)
    {
        int16_t buf[2*CHUNK];
        s->callback(buf, n, s->pdata);
        for (i = 0; i < 2*n; i++)
            mix[i] += buf[i] * s->volume;
    }
    else if (s->callback != NULL)
    {   /* 8 bit loop, pulled one source sample at a time */
        for (i = 0; i < n; i++)
        {
            s->pos += s->step;
            while (s->pos >= 0x10000)
            {
                uint8_t b;
                s->callback(&b, 1, s->pdata);
                s->last = (int16_t)((b - 0x80) * 256);
                s->pos -= 0x10000;
            }
            mix[2*i]   += s->last * s->volume;
            mix[2*i+1] += s->last * s->volume;
        }
    }
    else
    {
        for (i = 0; i < n; i++)
        {
            uint32_t p = s->pos >> 16;
            int a, b;
            float v;
            if (p >= s->length)
            {
                s->playing = false;
                break;
            }
            a = sample_at(s, p);
            b = sample_at(s, p + 1);
            v = (a + (b - a) * (int)((s->pos & 0xFFFF) >> 8) / 256) * s->volume;
            mix[2*i]   += v;
            mix[2*i+1] += v;
            s->pos += s->step;
        }
    }
}

void ce_audio_render(int16_t* out, unsigned int frames)
{
    float mix[2*CHUNK];
    unsigned int i, n;
    int v;

    pthread_mutex_lock(&lock);
    while (frames > 0)
    {
        n = (frames < CHUNK) ? frames : CHUNK;
        memset(mix, 0, sizeof(mix));
        for (v = 0; v < NB_VOICES; v++)
            if (voice[v].playing)
                mix_voice(&voice[v], mix, n);
        for (i = 0; i < 2*n; i++)
        {
            float s = muted ? 0.0f : mix[i];
            out[i] = (s > 32767.0f) ? 32767 : (s < -32768.0f) ? -32768 : (int16_t)s;
        }
        out += 2*n;
        frames -= n;
    }
    pthread_mutex_unlock(&lock);
}
