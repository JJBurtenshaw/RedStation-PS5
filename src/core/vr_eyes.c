/*
 * The game's picture for each eye of a PS VR2 headset, in full colour (src/core/vr_eyes.h).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "vr_eyes.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uint32_t *eyes[2];
static int eye_w, eye_h;
static uint32_t serial;

void vr_eyes_put(int eye, const void *pixels, unsigned width, unsigned height, size_t pitch)
{
    if (!pixels || !width || !height || width > VR_EYES_MAX_W || height > VR_EYES_MAX_H)
        return;
    pthread_mutex_lock(&lock);
    for (int e = 0; e < 2; ++e)
        if (!eyes[e])
            eyes[e] = (uint32_t *)malloc(sizeof(uint32_t) * VR_EYES_MAX_W * VR_EYES_MAX_H);
    if (eyes[0] && eyes[1])
    {
        const bool resized = (int)width != eye_w || (int)height != eye_h;
        eye_w = (int)width, eye_h = (int)height;
        for (int e = 0; e < 2; ++e)
        {
            /* the eye named, or both; a new size: both (the other eye's old picture no longer fits) */
            if (eye >= 0 && e != eye && !resized)
                continue;
            for (unsigned y = 0; y < height; ++y)
                memcpy(&eyes[e][(size_t)y * width], (const uint8_t *)pixels + (size_t)y * pitch, width * 4u);
        }
        if (++serial == 0)
            serial = 1;
    }
    pthread_mutex_unlock(&lock);
}

uint32_t vr_eyes_copy(uint32_t *left, uint32_t *right, int *width, int *height, uint32_t known)
{
    pthread_mutex_lock(&lock);
    const uint32_t now = eye_w > 0 ? serial : 0;
    if (now && now != known)
    {
        const size_t n = (size_t)eye_w * eye_h;
        memcpy(left, eyes[0], n * 4u);
        memcpy(right, eyes[1], n * 4u);
        *width = eye_w, *height = eye_h;
    }
    pthread_mutex_unlock(&lock);
    return now;
}

void vr_eyes_clear(void)
{
    pthread_mutex_lock(&lock);
    eye_w = eye_h = 0;
    pthread_mutex_unlock(&lock);
}
