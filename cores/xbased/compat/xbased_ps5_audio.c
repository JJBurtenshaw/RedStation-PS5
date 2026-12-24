/*
 * ChihiroStation: the APU's output (xbased's dev/apu/out.c without SDL): 48 kHz 16-bit stereo in a ring the APU's
 * frame thread fills, drained by the libretro core each frame (xbased_ps5_audio_take) into the host's audio batch.
 * One producer and one consumer: the ring is two counters, as out.c's. The frame thread waits on wake at its high
 * watermark, broadcast after each take.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "native/dev/apu/apu_int.h"

#include <stdlib.h>
#include <string.h>

int g_apu_out_channels = 2;
int16_t g_apu_frame6[256][6];
#define OUT_FRAME_BYTES 4 /* stereo (5.1 folded to it by the APU: apu_out_fit_channels) */

void nc_audio_set_channels(int n)
{
    (void)n;
    g_apu_out_channels = 2; /* the host mixes stereo */
}

void apu_out_fit_channels(void)
{
    g_apu_out_channels = 2;
}

static struct
{
    uint8_t *buf;
    uint32_t cap;
    uint64_t head, tail;
    int samples;
    pthread_cond_t *wake;
    uint32_t takes, short_takes, asked_max;
} g_out;

int apu_out_queued(void)
{
    return (int)(apu_ld_acq(&g_out.head) - apu_ld_acq(&g_out.tail));
}

void apu_out_push(const void *frame, int bytes)
{
    const uint64_t head = g_out.head;
    const uint32_t at = (uint32_t)(head % g_out.cap);
    const uint32_t first = MIN((uint32_t)bytes, g_out.cap - at);
    memcpy(g_out.buf + at, frame, first);
    memcpy(g_out.buf, (const uint8_t *)frame + first, (uint32_t)bytes - first);
    apu_st_rel(&g_out.head, head + (uint64_t)bytes);
}

int apu_out_asked_max(void)
{
    return (int)apu_ld(&g_out.asked_max);
}

void apu_out_stats(uint32_t *callbacks, uint32_t *short_callbacks)
{
    *callbacks = apu_xchg(&g_out.takes, 0);
    *short_callbacks = apu_xchg(&g_out.short_takes, 0);
}

int apu_out_open(int capacity_bytes, int samples, pthread_cond_t *wake)
{
    g_out.buf = calloc(1, (size_t)capacity_bytes);
    g_out.cap = (uint32_t)capacity_bytes;
    g_out.samples = samples;
    g_out.wake = wake;
    /* a libretro frame's worth (800 at 60 Hz) is what each take asks: the frame thread's watermarks from it */
    apu_st(&g_out.asked_max, 800u * OUT_FRAME_BYTES);
    nc_log("xbased-apu", "output: the libretro core's audio batch, %d frames a period", samples);
    return samples * OUT_FRAME_BYTES;
}

void nc_audio_set_volume(float v)
{
    (void)v;
}

void nc_audio_set_paused(bool on)
{
    (void)on;
}

/* The libretro core's frame: up to max stereo frames out of the ring (what's there); the frame thread woken */
int xbased_ps5_audio_take(int16_t *out, int max)
{
    if (!g_out.buf)
        return 0;
    const uint64_t tail = g_out.tail;
    uint64_t n = apu_ld_acq(&g_out.head) - tail;
    n -= n % OUT_FRAME_BYTES;
    if (n > (uint64_t)max * OUT_FRAME_BYTES)
        n = (uint64_t)max * OUT_FRAME_BYTES;
    const uint32_t at = (uint32_t)(tail % g_out.cap);
    const uint32_t first = MIN((uint32_t)n, g_out.cap - at);
    memcpy(out, g_out.buf + at, first);
    memcpy((uint8_t *)out + first, g_out.buf, (uint32_t)n - first);
    apu_st_rel(&g_out.tail, tail + n);
    apu_inc(&g_out.takes);
    if (n < 800u * OUT_FRAME_BYTES)
        apu_inc(&g_out.short_takes);
    if (g_out.wake)
        pthread_cond_broadcast(g_out.wake);
    return (int)(n / OUT_FRAME_BYTES);
}
