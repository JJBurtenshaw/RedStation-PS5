/*
 * YmirStation - draws the 3D jewel case (src/ui/case3d.c, as it is) on a PC into pictures, to look at the case, its
 * textures and its sizes without a console. The few platform calls case3d.c makes are stood in for here: a software
 * rasteriser does plat_draw_mesh (textured triangles, vertex colours, alpha blended over, as the SDL renderer does).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   tools/case-preview/run.sh [cover.png ...]   -> build/case-preview/*.png
 *   (StereoStation's cases: built with -DSTATION_SYSTEM_STEREO=1, CASE_KIND sms, nes, fc or fds)
 *
 *   case-preview <assets folder> <cover image> <out.ppm> <yaw> <pitch> <open> <case size: 0 by art, 1 square, 2 tall,
 *                3 the DVD case, 4 by the cover's shape (DVD, tall or jewel)>
 */
#include "../../src/platform/platform.h"
#include "../../src/ui/case3d.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 960
#define H 720

struct PlatTexture
{
    int w, h;
    uint8_t *rgba;
};

static float canvas[W * H][3];
static const char *assets;

void SwanStationPS5_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("  log: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

/* the PS VR2 headset's eyes (a VR app's 3D shelf): none here */
bool plat_draw_eyes(void)
{
    return false;
}

void plat_draw_view(int view)
{
    (void)view;
}

int plat_height(void)
{
    return 720; /* the picture's (H) */
}

void plat_asset_path(char *out, size_t size, const char *relative)
{
    snprintf(out, size, "%s/%s", assets, relative);
}

PlatTexture *plat_texture_create_mips(const uint8_t *rgba, int width, int height)
{
    PlatTexture *t = malloc(sizeof(*t));
    t->w = width, t->h = height;
    t->rgba = malloc((size_t)width * height * 4);
    memcpy(t->rgba, rgba, (size_t)width * height * 4);
    return t;
}

void plat_texture_size(const PlatTexture *t, int *width, int *height)
{
    *width = t ? t->w : 0;
    *height = t ? t->h : 0;
}

/* bilinear, clamped */
static void sample(const PlatTexture *t, float u, float v, float out[4])
{
    if (!t)
    {
        out[0] = out[1] = out[2] = out[3] = 1.0f;
        return;
    }
    u = fminf(fmaxf(u, 0.0f), 1.0f) * (t->w - 1);
    v = fminf(fmaxf(v, 0.0f), 1.0f) * (t->h - 1);
    int x0 = (int)u, y0 = (int)v, x1 = x0 + 1 < t->w ? x0 + 1 : x0, y1 = y0 + 1 < t->h ? y0 + 1 : y0;
    float fx = u - x0, fy = v - y0;
    for (int c = 0; c < 4; ++c)
    {
        float a = t->rgba[(y0 * t->w + x0) * 4 + c], b = t->rgba[(y0 * t->w + x1) * 4 + c];
        float d = t->rgba[(y1 * t->w + x0) * 4 + c], e = t->rgba[(y1 * t->w + x1) * 4 + c];
        out[c] = ((a * (1 - fx) + b * fx) * (1 - fy) + (d * (1 - fx) + e * fx) * fy) / 255.0f;
    }
}

static void unpack(uint32_t argb, float c[4])
{
    c[3] = ((argb >> 24) & 255) / 255.0f;
    c[0] = ((argb >> 16) & 255) / 255.0f;
    c[1] = ((argb >> 8) & 255) / 255.0f;
    c[2] = (argb & 255) / 255.0f;
}

static void triangle(const PlatTexture *t, const PlatVertex *a, const PlatVertex *b, const PlatVertex *c)
{
    float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabsf(area) < 1e-6f)
        return;
    int x0 = (int)fmaxf(floorf(fminf(a->x, fminf(b->x, c->x))), 0), x1 = (int)fminf(ceilf(fmaxf(a->x, fmaxf(b->x, c->x))), W - 1);
    int y0 = (int)fmaxf(floorf(fminf(a->y, fminf(b->y, c->y))), 0), y1 = (int)fminf(ceilf(fmaxf(a->y, fmaxf(b->y, c->y))), H - 1);
    float ca[4], cb[4], cc[4];
    unpack(a->argb, ca), unpack(b->argb, cb), unpack(c->argb, cc);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
        {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((b->x - px) * (c->y - py) - (b->y - py) * (c->x - px)) / area;
            float w1 = ((c->x - px) * (a->y - py) - (c->y - py) * (a->x - px)) / area;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0)
                continue;
            float tex[4], col[4];
            sample(t, w0 * a->u + w1 * b->u + w2 * c->u, w0 * a->v + w1 * b->v + w2 * c->v, tex);
            for (int k = 0; k < 4; ++k)
                col[k] = (w0 * ca[k] + w1 * cb[k] + w2 * cc[k]) * tex[k];
            float *dst = canvas[y * W + x];
            for (int k = 0; k < 3; ++k)
                dst[k] = col[k] * col[3] + dst[k] * (1 - col[3]);
        }
}

void plat_draw_mesh(PlatTexture *texture, const PlatVertex *v, int count, const int *indices, int index_count)
{
    if (indices)
    {
        for (int i = 0; i + 2 < index_count; i += 3)
            triangle(texture, &v[indices[i]], &v[indices[i + 1]], &v[indices[i + 2]]);
    }
    else
    {
        for (int i = 0; i + 2 < count; i += 3)
            triangle(texture, &v[i], &v[i + 1], &v[i + 2]);
    }
}

int main(int argc, char **argv)
{
    if (argc < 8)
    {
        fprintf(stderr, "usage: %s assets cover out.ppm yaw pitch open size\n", argv[0]);
        return 2;
    }
    assets = argv[1];
    int cw, ch, comp;
    uint8_t *px = stbi_load(argv[2], &cw, &ch, &comp, 4);
    if (!px)
    {
        fprintf(stderr, "can't read %s\n", argv[2]);
        return 1;
    }
    PlatTexture *cover = plat_texture_create_mips(px, cw, ch);
    for (int i = 0; i < W * H; ++i) /* the shelf's dark backdrop */
    {
        float g = 0.10f + 0.10f * (float)(i / W) / H;
        canvas[i][0] = g, canvas[i][1] = g, canvas[i][2] = g * 1.25f;
    }
    if (!case3d_available())
    {
        fprintf(stderr, "case model missing\n");
        return 1;
    }
    case3d_style(atoi(argv[7]) == 3 ? 1 : atoi(argv[7]) == 4 ? 2 : 0);
    case3d_size_mode(atoi(argv[7]) >= 3 ? 0 : atoi(argv[7]));
    float open = (float)atof(argv[6]);
    if (open > 0)
        case3d_launch(open, getenv("CASE_SPIN") ? (float)atof(getenv("CASE_SPIN")) : open * 6.0f,
                      getenv("CASE_TRAY") != NULL); /* CASE_TRAY: the case opened with its disc left lying in it (L3) */
    case3d_lighting(true);
    case3d_floor_shadow(1.0f);
    /* CASE_KIND: cart, cart32x (a snap case), hucard, box, boxsfc (CycleStation's boxes); CASE_ART: the disc's or the
     * cartridge's own picture (case3d_disc_art); CASE_BACK, CASE_SPINE: the case's back and spine pictures */
    const char *kind = getenv("CASE_KIND");
    if (kind && !strcmp(kind, "cart"))
        case3d_cartridge(1);
    else if (kind && !strcmp(kind, "cart32x"))
        case3d_cartridge(2);
    else if (kind && !strcmp(kind, "hucard"))
        case3d_hucard(true);
    else if (kind && (!strcmp(kind, "box") || !strcmp(kind, "boxsfc")))
    {
        case3d_boxes(true);
        case3d_box(!strcmp(kind, "box") ? 1 : 2);
    }
    /* StereoStation's (built with -DSTATION_SYSTEM_STEREO=1): sms, a Master System cartridge's snap case; nes, fc, the
     * NES's and the Famicom's boxes; fds, a Disk System game's case */
    else if (kind && !strcmp(kind, "sms"))
        case3d_cartridge(3);
    else if (kind && (!strcmp(kind, "nes") || !strcmp(kind, "fc") || !strcmp(kind, "fds")))
        case3d_box(!strcmp(kind, "nes") ? 1 : !strcmp(kind, "fc") ? 2 : 3);
    const char *extra[3] = {getenv("CASE_ART"), getenv("CASE_BACK"), getenv("CASE_SPINE")};
    PlatTexture *back = NULL, *spine = NULL;
    for (int e = 0; e < 3; ++e)
    {
        int ew, eh, ec;
        uint8_t *epx = extra[e] ? stbi_load(extra[e], &ew, &eh, &ec, 4) : NULL;
        if (!epx)
            continue;
        PlatTexture *t = plat_texture_create_mips(epx, ew, eh);
        if (e == 0)
            case3d_disc_art(t);
        else if (e == 1)
            back = t;
        else
            spine = t;
    }
    if (getenv("CASE_TOP")) /* CycleStation: the box's top end */
    {
        int tw, th, tc;
        uint8_t *tpx = stbi_load(getenv("CASE_TOP"), &tw, &th, &tc, 4);
        if (tpx)
            case3d_top_art(plat_texture_create_mips(tpx, tw, th));
    }
    if (getenv("CASE_ROUND"))
        case3d_turn_round();
    case3d_case_art(back, spine);
    /* the case fills the same height, tall or square, on the same table line */
    const float h = 360.0f / case3d_stretch(cover), table = H * 0.42f + 180.0f;
    case3d_draw(cover, W * 0.5f, table - h * 0.5f, h, (float)atof(argv[4]), (float)atof(argv[5]), 0xffffffffu, true);
    FILE *f = fopen(argv[3], "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; ++i)
        for (int k = 0; k < 3; ++k)
            fputc((int)(fminf(fmaxf(canvas[i][k], 0), 1) * 255 + 0.5f), f);
    fclose(f);
    return 0;
}
