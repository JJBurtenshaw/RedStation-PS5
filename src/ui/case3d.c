/*
 * SwanStationPS5 - a PS1 jewel case in 3D.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Four meshes of assets/case.obj, drawn back to front with their own UV: ntsc_case_back and ntsc_case_inner
 * (the tray, whose ribbed edge is the spine), ntsc_case_promo (the printed sheet: the game's cover goes here) and
 * ntsc_case_front (the clear lid, whose printed area is transparent, so the cover shows through it from behind).
 * The renderer only takes 2D triangles, so the model is turned and projected here; faces looking away are skipped and
 * the rest are sorted by depth inside each mesh. The textures are made by tools/make_case_textures.py.
 *
 * Launching a game plays case3d_launch's animation on the chosen case: its lid swings open on the hinge, the CD (the
 * model's ntsc_disc meshes, the game's cover under its printed ring) spins on its tray.
 *
 * A DVD case (case3d_style 1) is built here instead, without the model (draw_dvd_case), the CD on its hub.
 *
 * YmirStation: two sizes (case3d_size_mode). Japanese and European Saturn games came in CD jewel cases (the model as it
 * is), North American ones in taller, thicker cases: the case's parts are stretched upwards from the table
 * (case_stretch) and in depth about its middle (case_thick), its cover window with them, while the CD keeps its shape and
 * moves up to the tall case's middle and forwards with its tray (disc_dy, disc_dz).
 */
#include "case3d.h"

#include "../SwanStationPS5.h"
#include "../platform/platform.h"

#include "stb_image.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum CasePart
{
    PART_BACK,
    PART_INNER,
    PART_PROMO,
    PART_FRONT,
    CASE_PARTS,
    PART_DISC_TOP = CASE_PARTS, /* the CD: its printed face */
    PART_DISC_BOTTOM,           /* and its silver back */
    PART_COUNT
};

static const char *const part_names[PART_COUNT] = {"ntsc_case_back", "ntsc_case_inner", "ntsc_case_promo",
                                                   "ntsc_case_front", "ntsc_disc_front", "ntsc_disc_back"};
/* the part's picture (the promo's is the cover); its colour when the file is missing */
#define HINGE_FILE "case_hinge.png"
static const char *const part_files[PART_COUNT] = {"case_back.jpg", "case_inner.jpg", NULL,
                                                   "case_front.png", "case_disc.png", NULL};
static const uint32_t part_colors[PART_COUNT] = {0xff23232bu, 0xff0d0d11u, 0xff2a2a36u, 0xffa8b0b8u, 0xffd5d9e0u,
                                                 0xffc9ccd2u};

typedef struct
{
    int n; /* 3 or 4 */
    int v[4], t[4];
    bool inside; /* the inside of the closed case (walls looking inwards, the tray's floor): only seen with the lid open */
} Face;

typedef struct
{
    Face *faces;
    int count, cap;
} Mesh;

static float (*verts)[3];
static uint8_t *vpart; /* the part each vertex belongs to */
static float (*uvs)[2];
static int vert_count, vert_cap, uv_count, uv_cap;
static Mesh meshes[PART_COUNT];
static float case_h = 1.0f, case_w = 1.0f, case_d = 0.0f, case_floor;
/* The case being drawn: its height over the model's (1 the jewel case, more for a tall one), and how far its CD moves up
 * to stay in the middle. Set by case3d_draw. */
static float case_stretch = 1.0f, disc_dy = 0.0f;
/* ...and its depth over the model's (a tall case is twice as thick), and how far its CD moves forwards with the tray */
static float case_thick = 1.0f, disc_dz = 0.0f;
/* ...and how far its CD moves sideways (a DVD case's is in the middle of its back half) */
static float disc_dx = 0.0f;
/* the lid's hinge: its axis's x and z (the jewel case's left edge at HINGE_Z; a DVD case's spine, in its middle) */
static float hinge_x, hinge_z;
static int case_style; /* case3d_style: 0 the jewel case (the model), 1 the DVD case, 2 by the cover's shape */
static int draw_style; /* the case being drawn: 0 jewel (or tall), 1 DVD (case3d_draw, from its cover) */
/* ...and how much wider it is at its left (a tall case's grey strip down its front: SATURN_SPINE_EXTRA, else 0) */
static float spine_extra;
static int size_mode; /* case3d_size_mode: 0 by the cover's shape, 1 all square, 2 all tall */
/* Every tall case is the same size, the North American Saturn case's: its window TALL_ART_RATIO times as high as wide
 * (the usual cover scan's shape). A tall cover is fitted to it whole, stretched a little if its scan is another shape
 * (libretro-thumbnails' are 1.65 to 1.71, a few 1.54), so no case on the shelf is shorter or taller than the rest. A
 * cover TALL_ART_THRESHOLD times taller than the square window, or more, gets a tall case. */
#define TALL_ART_RATIO 1.68f
#define TALL_ART_THRESHOLD 1.18f
/* a tall case's depth over a jewel case's */
#define TALL_THICKNESS 2.8f
/* the tray's rim: beyond this height (either way) its points are the case's ends, inside it the CD's round bed */
#define TRAY_RIM_Y 27.6f
/* a point of case_inner's texture on the tray's plain black plastic (beside the hub) */
#define TRAY_PLAIN_U 0.464f
#define TRAY_PLAIN_V 0.5f
/* the tray's bed (z), and the CD's hub raised on it about x HUB_X (a HuCard's tray flattens it) */
#define TRAY_Z 0.29f
#define HUB_Z 0.6f
#define HUB_X 2.1f
static int load_state; /* 0 not tried, 1 loaded, -1 failed */

#define LIGHT_SCREEN_X 560.0f /* the light point, on the screen (px) */
#define LIGHT_HEIGHT 26.0f    /* above the case's middle (model units) */
#define LIGHT_DEPTH 70.0f     /* in front of the case's lid */
#define VIEW_DISTANCE_BASE 95.0f /* camera distance, in model units (the case is ~63 wide): near, for a strong perspective */
static float view_distance = VIEW_DISTANCE_BASE;
#define VIEW_DISTANCE view_distance

/* The PS VR2 headset's 3D shelf (RedStation; case3d_draw): each case is drawn once for the TV and once from each eye,
 * the camera moved eye_shift model units to the side and turned so the case's own plane (z = 0) stays where it is on
 * the screen (so a point at z moves by eye_shift * scale * (1 - persp)), and the whole case moved eye_push pixels (the
 * shelf's own depth: the cases beside the middle one further back). 0 and 0 for the TV. */
static float eye_shift, eye_push, push_next;
#define EYE_DX(scale, persp) (eye_shift * (scale) * (1.0f - (persp)) + eye_push)
#define EYE_SEPARATION 12.0f /* model units (the case is ~63 wide, the camera 95 away): a gentle, comfortable depth */

/* Where the cover goes: the lid's transparent printed area (the banner included: the downloaded cover has its own) (model units, from the template's UV). */
#define ART_X0 -25.8f
#define ART_X1 30.6f
#define ART_Y0 -27.15f
#define ART_Y1 27.05f
#define FRONT_Z 1.886f /* the lid's front plane */
#define SPINE_EDGE_X -26.63f /* where the lid's front plane begins: left of it is the ribbed strip */

static PlatTexture *part_tex[PART_COUNT];
static int tex_state[PART_COUNT]; /* 0 not tried, 1 made, -1 missing */
/* the game's own picture of its disc or cartridge (case3d_disc_art: another frontend's scan of it), drawn in place of
 * the CD's printed face or the generic cartridge: the next draw only */
static PlatTexture *disc_art_next, *disc_art;
static bool disc_wait_next, disc_hidden; /* case3d_disc_art_pending: the scan is on its way, nothing comes out yet */
static bool back_next; /* case3d_turn_round: the next case may turn round to its back */
static PlatTexture *back_art_next, *back_art, *spine_art_next, *spine_art; /* its back and spine pictures */
static PlatTexture *top_art_next, *top_art; /* a box's top end (case3d_top_art) */
static bool hucard_next, hucard;  /* a HuCard comes out instead of the CD (case3d_hucard): the next draw only */
static int box_next, box;        /* CycleStation: a cardboard box holding a cartridge (case3d_box): the next draw only */
static bool boxes_shelf;          /* CycleStation: the shelf's sizes are the boxes' (case3d_boxes) */
static int cart_next, cart;       /* MegaStation: a snap case holding a cartridge (case3d_cartridge): the next draw only */

#if defined(STATION_PCE)
/* TurboStation: a HuCard game's tray, a recess the card's shape instead of the CD's bed (case_inner_hucard.jpg; the
 * shared one if it is missing) */
static PlatTexture *hucard_tray_tex;
static int hucard_tray_state;

static PlatTexture *hucard_tray(void)
{
    if (!hucard_tray_state)
    {
        hucard_tray_state = -1;
        char path[512];
        plat_asset_path(path, sizeof(path), "case_inner_hucard.jpg");
        int w = 0, h = 0, comp = 0;
        unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
        if (rgba)
        {
            hucard_tray_tex = plat_texture_create_mips(rgba, w, h);
            stbi_image_free(rgba);
            hucard_tray_state = hucard_tray_tex ? 1 : -1;
        }
        SwanStationPS5_log("case3d: case_inner_hucard.jpg %s", hucard_tray_state > 0 ? "ready" : "missing");
    }
    return hucard_tray_tex;
}
#endif

static PlatTexture *part_texture(int part)
{
#if defined(STATION_PCE)
    if (part == PART_INNER && hucard && hucard_tray())
        return hucard_tray_tex;
#endif
    if (!part_files[part] || tex_state[part])
        return part_tex[part];
    tex_state[part] = -1;
    char path[512];
    plat_asset_path(path, sizeof(path), part_files[part]);
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (!rgba)
    {
        SwanStationPS5_log("case3d: can't read %s", path);
        return NULL;
    }
    part_tex[part] = plat_texture_create_mips(rgba, w, h);
    stbi_image_free(rgba);
    tex_state[part] = part_tex[part] ? 1 : -1;
    SwanStationPS5_log("case3d: %s %dx%d %s", part_files[part], w, h, part_tex[part] ? "ready" : "texture failed");
    return part_tex[part];
}

/* the lid's front over the ribbed strip at the case's left, scratched clear plastic (assets/case_hinge.png) */
static PlatTexture *hinge_tex;
static int hinge_state;

static PlatTexture *hinge_texture(void)
{
    if (hinge_state)
        return hinge_tex;
    hinge_state = -1;
    char path[512];
    plat_asset_path(path, sizeof(path), HINGE_FILE);
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (!rgba)
        return NULL;
    hinge_tex = plat_texture_create_mips(rgba, w, h);
    stbi_image_free(rgba);
    hinge_state = hinge_tex ? 1 : -1;
    return hinge_tex;
}

/* the lid's paper seen from behind, with the lid open: the app's logo and name (assets/case_lidback.png; a tall case's,
 * as tall as its window, assets/case_lidback_tall.png, so the logo keeps its shape) */
static PlatTexture *lidback_tex[2];
static int lidback_state[2];

static PlatTexture *lidback_texture(bool tall)
{
    const int k = tall ? 1 : 0;
    if (lidback_state[k])
        return lidback_tex[k];
    lidback_state[k] = -1;
    char path[512];
    plat_asset_path(path, sizeof(path), tall ? "case_lidback_tall.png" : "case_lidback.png");
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (!rgba)
    {
        lidback_tex[k] = tall ? lidback_texture(false) : NULL; /* no tall one: the square one, stretched */
        return lidback_tex[k];
    }
    lidback_tex[k] = plat_texture_create_mips(rgba, w, h);
    stbi_image_free(rgba);
    lidback_state[k] = lidback_tex[k] ? 1 : -1;
    return lidback_tex[k];
}

static bool add_face(Mesh *m, const Face *f)
{
    if (m->count == m->cap)
    {
        int cap = m->cap ? m->cap * 2 : 128;
        Face *grown = realloc(m->faces, (size_t)cap * sizeof(Face));
        if (!grown)
            return false;
        m->faces = grown;
        m->cap = cap;
    }
    m->faces[m->count++] = *f;
    return true;
}

static void parse(char *text)
{
    int part = -1;
    for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n"))
    {
        if (line[0] == 'v' && line[1] == ' ')
        {
            float x, y, z;
            if (sscanf(line + 2, "%f %f %f", &x, &y, &z) != 3)
                continue;
            if (vert_count == vert_cap)
            {
                int cap = vert_cap ? vert_cap * 2 : 256;
                float(*grown)[3] = realloc(verts, (size_t)cap * sizeof(*verts));
                if (!grown)
                    return;
                verts = grown;
                uint8_t *parts = realloc(vpart, (size_t)cap);
                if (!parts)
                    return;
                vpart = parts;
                vert_cap = cap;
            }
            verts[vert_count][0] = x;
            verts[vert_count][1] = y;
            verts[vert_count][2] = z;
            vpart[vert_count] = 0xff;
            ++vert_count;
        }
        else if (line[0] == 'v' && line[1] == 't')
        {
            float u, v;
            if (sscanf(line + 2, "%f %f", &u, &v) != 2)
                continue;
            if (uv_count == uv_cap)
            {
                int cap = uv_cap ? uv_cap * 2 : 256;
                float(*grown)[2] = realloc(uvs, (size_t)cap * sizeof(*uvs));
                if (!grown)
                    return;
                uvs = grown;
                uv_cap = cap;
            }
            uvs[uv_count][0] = u;
            uvs[uv_count][1] = v;
            ++uv_count;
        }
        else if (line[0] == 'o' && line[1] == ' ')
        {
            char name[64] = "";
            sscanf(line + 2, "%63s", name);
            part = -1;
            for (int i = 0; i < PART_COUNT; ++i)
                if (strcmp(name, part_names[i]) == 0)
                    part = i;
        }
        else if (line[0] == 'f' && line[1] == ' ' && part >= 0)
        {
            Face f = {0, {0}, {0}, false};
            for (char *p = line + 2; *p && f.n < 4;)
            {
                while (*p == ' ')
                    ++p;
                if (!*p)
                    break;
                int vi = atoi(p), ti = 0;
                char *slash = strchr(p, '/');
                char *space = strchr(p, ' ');
                if (slash && (!space || slash < space))
                    ti = atoi(slash + 1);
                if (vi < 1 || vi > vert_count)
                    break;
                f.v[f.n] = vi - 1;
                f.t[f.n] = ti >= 1 && ti <= uv_count ? ti - 1 : -1;
                ++f.n;
                while (*p && *p != ' ')
                    ++p;
            }
            if (f.n >= 3)
            {
                if (part == PART_PROMO)
                {
                    /* the printed sheet is modelled facing away: turn it to the front */
                    for (int a = 0, b = f.n - 1; a < b; ++a, --b)
                    {
                        int t = f.v[a];
                        f.v[a] = f.v[b];
                        f.v[b] = t;
                    }
                }
                add_face(&meshes[part], &f);
                for (int k = 0; k < f.n; ++k)
                    vpart[f.v[k]] = (uint8_t)part;
            }
        }
    }
}

/* The model has the inside of the case too (the faces of the walls that look inwards, the tray's floor and hub). The
 * case is closed: none of that may ever show through, so those faces are flagged and only the outer shell is drawn (the
 * faces looking away from the middle of the case, and from the tray only its front: the spine and the rim around the
 * cover). With the lid open the flagged ones are drawn too. */
static void prune_interior(void)
{
    for (int part = 0; part < CASE_PARTS; ++part)
    {
        Mesh *m = &meshes[part];
        for (int i = 0; i < m->count; ++i)
        {
            Face *f = &m->faces[i];
            float c[3] = {0, 0, 0}, min_z = 1e9f;
            for (int k = 0; k < f->n; ++k)
                for (int a = 0; a < 3; ++a)
                    c[a] += verts[f->v[k]][a] / f->n;
            for (int k = 0; k < f->n; ++k)
                min_z = fminf(min_z, verts[f->v[k]][2]);
            const float *p0 = verts[f->v[0]], *p1 = verts[f->v[1]], *p2 = verts[f->v[2]];
            float u[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]}, v[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
            float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
            const float outward = n[0] * c[0] + n[1] * c[1] + n[2] * c[2];
            bool keep = outward >= 0.0f;
            if (part == PART_INNER)
                keep = min_z > 1.3f && outward >= 0.0f;
            f->inside = !keep;
        }
    }
}

bool case3d_available(void)
{
    if (load_state)
        return load_state > 0;
    load_state = -1;
    char path[512];
    plat_asset_path(path, sizeof(path), "case.obj");
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return false;
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *text = size > 0 ? malloc((size_t)size + 1) : NULL;
    if (text && fread(text, 1, (size_t)size, fp) == (size_t)size)
    {
        text[size] = 0;
        parse(text);
    }
    free(text);
    fclose(fp);

    for (int i = 0; i < PART_COUNT; ++i)
        if (meshes[i].count == 0)
            return false;
    prune_interior();
    /* measures of the case as a whole */
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < CASE_PARTS; ++i)
        for (int f = 0; f < meshes[i].count; ++f)
            for (int k = 0; k < meshes[i].faces[f].n; ++k)
            {
                const float *p = verts[meshes[i].faces[f].v[k]];
                for (int a = 0; a < 3; ++a)
                {
                    lo[a] = fminf(lo[a], p[a]);
                    hi[a] = fmaxf(hi[a], p[a]);
                }
            }
    case_h = hi[1] - lo[1];
    case_w = hi[0] - lo[0];
    case_d = hi[2] - lo[2];
    case_floor = lo[1];
    load_state = case_h > 0.0f && case_w > 0.0f ? 1 : -1;
    return load_state > 0;
}

/* the window's height over its width, the square case's */
#define WINDOW_RATIO ((ART_Y1 - ART_Y0) / (ART_X1 - ART_X0))

void case3d_size_mode(int mode)
{
    size_mode = mode < 0 || mode > 2 ? 0 : mode;
}

/* ---- The DVD case (case3d_style 1): an Amaray keep case, 135 x 190 x 14 mm (the jewel case is 142 wide: 63.1 model
 * units), its black plastic with rounded corners, the cover under the clear sleeve over almost all its front, its
 * spine (case_dvd_spine.png) down its left. It opens like a book on its spine: the front half swings away, the back
 * half holds the CD on its hub. Built here, without a model. */
#define DVD_CASE_W 60.0f
#define DVD_CASE_H 84.5f
#define DVD_CASE_D 6.2f
#define DVD_CASE_CORNER 2.4f /* the corners' radius */
/* MegaStation: a Mega Drive / Genesis cartridge's snap case (case3d_cartridge), built the same way: its black plastic
 * clamshell, 133 x 190 x 25 mm, opening like a book, the cartridge held in a recess of its back half */
#define SNAP_CASE_W 59.1f
#define SNAP_CASE_H 84.4f
#define SNAP_CASE_D 11.0f
#define SNAP_CASE_CORNER 1.3f
#if defined(STATION_VB)
/* RedStation: a Virtual Boy game's cardboard box (case3d_box), close to square: about 150 x 150 x 38 mm, its height
 * following its cover's shape (the covers run from square to a little wider than high) */
#define BOX_W 66.6f
#define BOX_H 66.6f          /* the shelf's sizes (case3d_box_base) */
#define BOX_DEPTH 0.253f     /* its depth over its height */
#define BOX_RATIO_MIN 0.9f   /* the cover's width over its height, kept within these */
#define BOX_RATIO_MAX 1.45f
#elif defined(STATION_STEREO)
/* StereoStation: an NES game's cardboard box (case3d_box 1), 127 x 181 x 25 mm, standing; a Famicom game's (2) the
 * same, its height by its cover; and a Famicom Disk System game's clear plastic case (3), about 102 x 134 x 15 mm, its
 * front flipping down to the yellow disk inside */
#define BOX_W 56.4f
#define BOX_H 80.4f          /* the NES box's, the shelf's sizes (case3d_box_base) */
#define BOX_DEPTH 0.14f      /* its depth over its height */
#define BOX_RATIO_MIN 0.62f
#define BOX_RATIO_MAX 0.85f
#define FDS_CASE_W 44.0f     /* the case: about 99 mm wide, as high as its cover's shape makes it (the insert, uncropped) */
#define FDS_CASE_H 58.6f     /* (the depth's reference: about 10 mm) */
#define FDS_CASE_DEPTH 0.075f
#define FDS_DISK_RATIO (76.0f / 90.0f) /* the disk, 76 x 90 mm: as large as the case holds (fds_dw, fds_dh) */
#define FDS_DISK_FLOOR -0.5f /* its bottom on the case's floor (its band down to the case's bottom edge) */
#define FDS_BAND 0.13f       /* the disk's raised band, NINTENDO embossed on it: its bottom 13% (Skraper's scans: 12%) */
#define FDS_OPEN_GROW 1.5f   /* opened: the disk this much larger, out in front */
#define FDS_SCAN_MARGIN 0.015f /* the clear border round a disk's scan (Skraper's: 1.5% of its width) */
#define FDS_CLEAR 0x58       /* the clear plastic's opacity (of 255) */

#define FDS_LID_OPEN 1.62f   /* the front, flipped down (a little past level): radians */
#else
/* CycleStation: a Super Nintendo game's cardboard box (case3d_box), 184 x 133 x 38 mm for a North American one */
#define BOX_W 81.8f
#define BOX_H 59.1f          /* the North American box's, the shelf's sizes (case3d_box_base) */
#define BOX_DEPTH 0.286f     /* its depth over its height */
#define BOX_RATIO_MIN 1.15f
#define BOX_RATIO_MAX 1.95f
#endif
/* the case drawn: a DVD case's sizes, or a snap case's */
static float box_w = DVD_CASE_W, box_h = DVD_CASE_H, box_d = DVD_CASE_D, box_corner = DVD_CASE_CORNER;
#define DVD_W box_w
#define DVD_H box_h
#define DVD_D box_d
#define DVD_CORNER box_corner
#define DVD_RIM 1.1f     /* the black plastic round the sleeve's picture */
#define DVD_WALL 0.45f   /* the back half's walls and floor */
#define DVD_HUB_R 6.6f   /* the hub's teeth, round the CD's hole */

void case3d_style(int style)
{
    case_style = style == 1 || style == 2 ? style : 0;
}

/* A DVD cover is 1.41 times as high as wide (190 x 135 mm), between a square CD cover and a tall Saturn one (1.68) */
#define DVD_ART_MIN 1.30f
#define DVD_ART_MAX 1.55f

/* the kind of case a cover gets: 1 a DVD case (every one, or by its shape), else 0 (a jewel or a tall one) */
static int style_of(const PlatTexture *cover)
{
    if (case_style != 2)
        return case_style;
    int tw = 0, th = 0;
    if (cover)
        plat_texture_size(cover, &tw, &th);
    const float ratio = tw > 0 && th > 0 ? (float)th / (float)tw : 0.0f;
    return ratio >= DVD_ART_MIN && ratio <= DVD_ART_MAX ? 1 : 0;
}

/* MegaStation: a snap case's height over a jewel case's */
float case3d_snap_stretch(void)
{
    return case3d_available() ? SNAP_CASE_H / case_h : 1.0f;
}

static float dvd_stretch(void)
{
    return case3d_available() ? DVD_CASE_H / case_h : 1.0f;
}

float case3d_tall_stretch(void)
{
    return TALL_ART_RATIO / WINDOW_RATIO;
}

float case3d_max_stretch(void)
{
    if (case_style == 1)
        return dvd_stretch();
    if (case_style == 2) /* DVD cases among tall ones: the taller */
        return fmaxf(dvd_stretch(), case3d_tall_stretch());
    return case3d_tall_stretch(); /* every tall case is the same */
}

float case3d_stretch(const PlatTexture *cover)
{
    if (style_of(cover) == 1)
        return dvd_stretch(); /* every DVD case is the same */
    if (size_mode == 1)
        return 1.0f;
    int tw = 0, th = 0;
    if (cover)
        plat_texture_size(cover, &tw, &th);
    /* the art's height over the square window's */
    const float art = tw > 0 && th > 0 ? (float)th / (float)tw / WINDOW_RATIO : 0.0f;
    /* a tall cover gets the tall case; a square one (or none yet) its jewel case, or with "All tall" the tall case too
     * (the square art cropped to it) */
    return art >= TALL_ART_THRESHOLD || size_mode == 2 ? case3d_tall_stretch() : 1.0f;
}

float case3d_aspect(void)
{
    if (boxes_shelf)
        return case3d_available() ? BOX_W / case_h : 1.0f;
    return case3d_available() ? case_w / case_h : 1.0f;
}

float case3d_thickness(float stretch)
{
    if (case_style == 1 || (case_style == 2 && fabsf(stretch - dvd_stretch()) < 1e-4f))
        return case3d_available() ? DVD_CASE_D / case_d : 1.0f;
    /* every tall case (whatever its art's height) is TALL_THICKNESS deep */
    const float t = fminf(fmaxf((stretch - 1.0f) / (TALL_ART_THRESHOLD - 1.0f), 0.0f), 1.0f);
    return 1.0f + (TALL_THICKNESS - 1.0f) * t;
}

float case3d_depth(void)
{
    if (boxes_shelf)
        return case3d_available() ? BOX_H * BOX_DEPTH / case_h : 0.0f;
    /* the deepest case the size mode shows (the shelf spaces the turned cases by it) */
    const float dvd = case3d_available() ? DVD_CASE_D / case_d : 1.0f;
    const float jewel = size_mode == 1 ? 1.0f : case3d_thickness(case3d_tall_stretch());
    const float thick = case_style == 1 ? dvd : case_style == 2 ? fmaxf(dvd, jewel) : jewel;
    return case3d_available() ? case_d * thick / case_h : 0.0f;
}

float case3d_max_pitch(void)
{
    /* enough to see the top (or the bottom) edge */
    return case3d_available() ? 0.62f : 0.0f;
}

float case3d_max_yaw(void)
{
    /* the back of the case shows from a quarter turn on (90 degrees, at any tilt): its sides are meant to be seen */
    return case3d_available() ? 1.40f : 0.0f;
}

/* the turn of the case being drawn: yaw about the vertical axis, then pitch about the horizontal one */
static float turn_c, turn_s, tilt_c, tilt_s;

static void turn_point(float x, float y, float z, float *ox, float *oy, float *oz)
{
    const float x1 = x * turn_c + z * turn_s, z1 = -x * turn_s + z * turn_c;
    *ox = x1;
    *oy = y * tilt_c + z1 * tilt_s;
    *oz = -y * tilt_s + z1 * tilt_c;
}

/* The launch animation (case3d_launch), taken by the next case3d_draw only. */
static float launch_open, launch_spin, disc_lift, disc_scale = 1.0f;
static bool launch_on, launch_tray;
static float lid_c = 1.0f, lid_s, disc_c = 1.0f, disc_s;
static float draw_cx, draw_scale = 1.0f; /* the case being drawn: its centre on the screen and px per model unit */
static bool lighting_on = true;                  /* case3d_lighting: the cover's light */
static float floor_shadow_strength = 1.0f;       /* case3d_floor_shadow: how dark the patch under the case is */
static bool matte_next, matte;           /* the cover sheet is lit like paper (case3d_matte): taken by the next draw only */

#define LID_OPEN 2.2689f    /* the lid's full swing, radians: 130 degrees */
#define HINGE_Z 1.64f       /* the hinge's axis: the lid's middle, at the case's left edge */
#define DISC_REST 1.04f      /* the CD lying in its case: this much larger than the model's tray holds it, filling it to its edges */
#define DISC_GROW 0.30f      /* the CD grows by this much (0.1 = 10%) as it comes towards the screen while it spins */
#define HUCARD_GROW 0.35f    /* a HuCard doesn't spin: it only grows a little as it comes out */
#define HUCARD_BIG 1.4f      /* a HuCard's own scan is shown this much larger than the card's size beside the case's
                                (from the start, before it grows); the drawn card keeps its size */
#define HUCARD_W 24.0f       /* a HuCard, 54 x 85 mm, in the model's units (a jewel case is 63 wide) */
#define HUCARD_H 37.8f
#define DISC_CX 2.156f      /* the CD's centre in the model, and its radii */
#define DISC_CY (-0.054f)
#define DISC_R 27.3f
#define DISC_HUB 8.2f
#define DISC_MID_Z 0.285f   /* the CD's middle, on the tray */
#define DISC_TOP_Z 0.513f
#define DISC_BED_Z 0.057f   /* the tray's bed, under the CD */

/* a point of the lid, swung open on the hinge */
static void lid_point(float x, float y, float z, float *ox, float *oy, float *oz)
{
    const float hx = hinge_x, hz = hinge_z, dx = x - hx, dz = z - hz;
    *ox = hx + dx * lid_c - dz * lid_s;
    *oy = y;
    *oz = hz + dx * lid_s + dz * lid_c;
}

/* a direction of the lid (turned by the swing, not moved) */
static void lid_vector(float x, float y, float z, float *ox, float *oy, float *oz)
{
    *ox = x * lid_c - z * lid_s;
    *oy = y;
    *oz = x * lid_s + z * lid_c;
}

/* The tray of a tall case: its round bed for the CD keeps its shape and moves up with the CD (disc_dy); only its rim, at
 * the top and the bottom of the case, follows the case's ends, the walls between stretching to meet them. */
static float tray_y(float y)
{
    const float rim = TRAY_RIM_Y;
    if (y >= rim)
        return case_floor + (y - case_floor) * case_stretch;
    if (y <= -rim)
        return y;
    return y + disc_dy;
}

/* a point of the CD: spun about its axis, on its tray */
static void disc_point(float x, float y, float z, float *ox, float *oy, float *oz)
{
    const float dx = (x - DISC_CX) * disc_scale, dy = (y - DISC_CY) * disc_scale;
    *ox = DISC_CX + disc_dx + dx * disc_c - dy * disc_s;
    *oy = DISC_CY + disc_dy + dx * disc_s + dy * disc_c; /* disc_dy: the middle of a tall case */
    *oz = z + disc_dz + disc_lift;
}

typedef struct
{
    float x, y, z; /* turned */
    float sx, sy;  /* on screen */
    float h;       /* height above the table (the same for a point and its mirror image) */
} Pt;

/* The case stands on a table: its image in the table is the case turned over the table's plane (model units). */
typedef struct
{
    float reach, near_a; /* how high the image still shows (it fades out upwards), its opacity at the table */
} Mirror;

static uint32_t shade_color(float k, uint32_t rgb)
{
    float r = k * ((rgb >> 16) & 0xff), g = k * ((rgb >> 8) & 0xff), b = k * (rgb & 0xff);
    r = r > 255.0f ? 255.0f : r;
    g = g > 255.0f ? 255.0f : g;
    b = b > 255.0f ? 255.0f : b;
    return (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
}

/* the image fades out with the height above the table */
static void fade_vertex(PlatVertex *q, const Mirror *mirror, float height)
{
    float fade = 1.0f - height / mirror->reach;
    fade = fade < 0.0f ? 0.0f : fade > 1.0f ? 1.0f : fade;
    float a = ((q->argb >> 24) & 0xff) * mirror->near_a * fade;
    q->argb = (q->argb & 0x00ffffffu) | (uint32_t)a << 24;
}

/* Draws one mesh's faces looking at the camera, far to near. `cover` is the promo's picture. With `mirror`, `pts` are
 * the points of the case's image in the table. */
static void draw_part(int part, const Pt *pts, PlatTexture *cover, uint32_t tint, const Mirror *mirror)
{
    static const float light[3] = {-0.36f, 0.50f, 0.79f};
    const float flip = mirror ? -1.0f : 1.0f; /* turning over the table reverses the winding */
    PlatTexture *tex = part == PART_PROMO ? cover : part_texture(part);
    const Mesh *m = &meshes[part];
    const bool show_inside = launch_on && launch_open > 0.01f; /* the lid is open: the inside of the case shows */
    enum { MAX_FACES = 128 };
    int order[MAX_FACES];
    float depth[MAX_FACES], shade[MAX_FACES];
    bool paper_back[MAX_FACES]; /* the cover paper seen from behind: plain, with the lid open */
    int n = 0;
    for (int i = 0; i < m->count && n < MAX_FACES; ++i)
    {
        const Face *f = &m->faces[i];
        if (f->inside && !show_inside)
            continue;
        const Pt *a = &pts[f->v[0]], *b = &pts[f->v[1]], *c = &pts[f->v[2]];
        float ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z;
        float vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
        float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        float len = sqrtf(nx * nx + ny * ny + nz * nz);
        if (len < 1e-6f)
            continue;
        len *= flip;
        nx /= len;
        ny /= len;
        nz /= len;
        /* looking away from the camera (at (0, 0, VIEW_DISTANCE)) */
        bool away = nx * (0.0f - a->x) + ny * (0.0f - a->y) + nz * (VIEW_DISTANCE - a->z) <= 0.0f;
        if (away && !(part == PART_PROMO && show_inside))
            continue;
        float d = 0.0f;
        for (int k = 0; k < f->n; ++k)
            d += pts[f->v[k]].z;
        float lit = nx * light[0] + ny * light[1] + nz * light[2];
        paper_back[n] = away;
        order[n] = i;
        depth[n] = d / f->n;
        shade[n] = lit > 0.0f ? lit : 0.0f;
        ++n;
    }
    /* far (small z) first */
    for (int i = 1; i < n; ++i)
    {
        int o = order[i];
        float d = depth[i], s = shade[i];
        bool pb = paper_back[i];
        int j = i - 1;
        for (; j >= 0 && depth[j] > d; --j)
        {
            order[j + 1] = order[j];
            depth[j + 1] = depth[j];
            shade[j + 1] = shade[j];
            paper_back[j + 1] = paper_back[j];
        }
        order[j + 1] = o;
        depth[j + 1] = d;
        shade[j + 1] = s;
        paper_back[j + 1] = pb;
    }

    static PlatVertex out[MAX_FACES * 6], flat_out[MAX_FACES * 6];
    int count = 0, flat_count = 0;
    /* the cover keeps its proportions: it fills the lid's window and what overflows is cropped (centred). TurboStation's
     * covers (HuCard boxes, CD inserts) are stretched to the window instead, whole (STATION_JEWEL_ONLY) */
    float cover_u = 1.0f, cover_v = 1.0f;
#if defined(STATION_JEWEL_ONLY)
    if (false)
#else
    if (part == PART_PROMO && cover)
#endif
    {
        int tw = 1, th = 1;
        plat_texture_size(cover, &tw, &th);
        const float win_w = ART_X1 - ART_X0, win_h = (ART_Y1 - ART_Y0) * case_stretch; /* taller in a tall case */
        const float fit = fmaxf(win_w / (float)tw, win_h / (float)th);
        cover_u = win_w / ((float)tw * fit);
        cover_v = win_h / ((float)th * fit);
        /* a tall cover in the tall case: stretched to the case's window, whole (a scan a little squatter or taller) */
        if (case_stretch > 1.0f && (float)th / (float)tw / WINDOW_RATIO >= TALL_ART_THRESHOLD)
            cover_u = cover_v = 1.0f;
    }
    const uint32_t base = tex ? (tint & 0x00ffffffu) : shade_color(1.0f, part_colors[part]);
    const float tr = ((tint >> 16) & 0xff) / 255.0f, tg = ((tint >> 8) & 0xff) / 255.0f, tb = (tint & 0xff) / 255.0f;
    const uint32_t alpha = tint & 0xff000000u;
    for (int i = 0; i < n; ++i)
    {
        const Face *f = &m->faces[order[i]];
        /* the pictures carry their own light: a little shading keeps the case's volume */
        const float k = lighting_on || part != PART_PROMO ? 0.62f + 0.38f * shade[i] : 1.0f;
        uint32_t rgb = shade_color(k, tex ? 0xffffffu : base);
        rgb = (uint32_t)(((rgb >> 16) & 0xff) * tr) << 16 | (uint32_t)(((rgb >> 8) & 0xff) * tg) << 8 |
              (uint32_t)((rgb & 0xff) * tb);
        PlatVertex q[4];
        const bool plain = paper_back[i];
        /* the paper's back is lit like paper: plain diffuse light from the light point of the plastic's glare, so it
         * darkens as it turns away from the light and brightens towards it (matte: no shine) */
        float side[3] = {0.0f, 0.0f, 0.0f};
        /* lit like matte paper: the cover sheet with the picture of a game without a cover, and all that the open lid shows
         * (the lid's back, the tray's inside) */
        const bool paper_lit = plain || (matte && part == PART_PROMO) || (show_inside && f->inside) ||
                              part == PART_DISC_TOP || part == PART_DISC_BOTTOM; /* the CD takes the light too */
        if (paper_lit)
        {
            const Pt *pa = &pts[f->v[0]], *pb = &pts[f->v[1]], *pc = &pts[f->v[2]];
            const float ux = pb->x - pa->x, uy = pb->y - pa->y, uz = pb->z - pa->z;
            const float vx = pc->x - pa->x, vy = pc->y - pa->y, vz = pc->z - pa->z;
            float gx = uy * vz - uz * vy, gy = uz * vx - ux * vz, gz = ux * vy - uy * vx;
            const float gl = sqrtf(gx * gx + gy * gy + gz * gz);
            if (gl > 1e-6f)
            {
                /* the side that shows: its winding's normal (they look at the camera), the opposite one for the cover's
                 * back (plain) */
                const float flip_side = plain ? -1.0f : 1.0f;
                side[0] = flip_side * gx / gl;
                side[1] = flip_side * gy / gl;
                side[2] = flip_side * gz / gl;
            }
        }
        for (int v = 0; v < f->n; ++v)
        {
            const float *p = verts[f->v[v]];
            q[v].x = pts[f->v[v]].sx;
            q[v].y = pts[f->v[v]].sy;
            if (plain)
            {
                /* seen from behind: across the window, mirrored, so the text reads */
                float u = 1.0f - (p[0] - ART_X0) / (ART_X1 - ART_X0), w = 1.0f - (p[1] - ART_Y0) / (ART_Y1 - ART_Y0);
                q[v].u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
                q[v].v = w < 0.0f ? 0.0f : w > 1.0f ? 1.0f : w;
            }
            else if (part == PART_PROMO)
            {
                /* the cover across the lid's window (the plane is a little larger: its border hides under the frame) */
                float u = 0.5f + ((p[0] - ART_X0) / (ART_X1 - ART_X0) - 0.5f) * cover_u;
                float w = 0.5f + (0.5f - (p[1] - ART_Y0) / (ART_Y1 - ART_Y0)) * cover_v;
                q[v].u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
                q[v].v = w < 0.0f ? 0.0f : w > 1.0f ? 1.0f : w;
            }
            else if (f->t[v] >= 0)
            {
                q[v].u = uvs[f->t[v]][0];
                q[v].v = 1.0f - uvs[f->t[v]][1]; /* OBJ's v runs upwards */
            }
            else
                q[v].u = q[v].v = 0.0f;
            if (part == PART_INNER && case_stretch > 1.0f)
            {
                /* a tall case's tray: a wall stretched from the CD's bed to the case's end takes the bed's plain black
                 * plastic, not the thin rim smeared along it */
                bool spans = false;
                for (int k = 0; k < f->n; ++k)
                    spans |= fabsf(verts[f->v[k]][1]) >= TRAY_RIM_Y;
                if (spans)
                {
                    q[v].u = TRAY_PLAIN_U;
                    q[v].v = TRAY_PLAIN_V;
                }
            }
            q[v].argb = alpha | rgb;
            if (paper_lit)
            {
                const Pt *pp = &pts[f->v[v]];
                float dx = (LIGHT_SCREEN_X - draw_cx) / draw_scale - pp->x, dy = LIGHT_HEIGHT - pp->y, dz = LIGHT_DEPTH - pp->z;
                const float dl = sqrtf(dx * dx + dy * dy + dz * dz);
                const float lambert = fmaxf((side[0] * dx + side[1] * dy + side[2] * dz) / dl, 0.0f);
                const float kk = lighting_on || part != PART_PROMO ? fminf(0.42f + 0.62f * lambert, 1.0f) : 1.0f;
                q[v].argb = alpha | (uint32_t)(255.0f * kk * tr) << 16 | (uint32_t)(255.0f * kk * tg) << 8 | (uint32_t)(255.0f * kk * tb);
            }
            if (mirror)
                fade_vertex(&q[v], mirror, pts[f->v[v]].h);
        }
        PlatVertex *dst = plain ? flat_out : out;
        int *dn = plain ? &flat_count : &count;
        dst[(*dn)++] = q[0];
        dst[(*dn)++] = q[1];
        dst[(*dn)++] = q[2];
        if (f->n == 4)
        {
            dst[(*dn)++] = q[0];
            dst[(*dn)++] = q[2];
            dst[(*dn)++] = q[3];
        }
    }
    if (count)
        plat_draw_mesh(tex, out, count, NULL, 0);
    if (flat_count)
        plat_draw_mesh(lidback_texture(case_stretch > 1.0f), flat_out, flat_count, NULL, 0);
}

/* The case's footprint on the table and a soft shade around it, so it sits there instead of floating. */
static void draw_contact_shadow(float c, float s, float cx, float cy, float scale, float tint_alpha)
{
    const float hw = (draw_style == 1 ? DVD_W : case_w) * 0.5f, hd = case_d * case_thick * 0.5f, grow = 5.0f;
    const float hl = hw + spine_extra; /* the left edge (a tall case is wider there) */
    const float ring[2][4][2] = {{{-hl, -hd}, {hw, -hd}, {hw, hd}, {-hl, hd}},
                                 {{-hl - grow, -hd - grow}, {hw + grow, -hd - grow}, {hw + grow, hd + grow * 1.6f},
                                  {-hl - grow, hd + grow * 1.6f}}};
    PlatVertex v[2][4];
    for (int r = 0; r < 2; ++r)
        for (int i = 0; i < 4; ++i)
        {
            float x = ring[r][i][0] * c + ring[r][i][1] * s, z = -ring[r][i][0] * s + ring[r][i][1] * c;
            float persp = VIEW_DISTANCE / (VIEW_DISTANCE - z);
            v[r][i].x = cx + x * scale * persp + EYE_DX(scale, persp);
            v[r][i].y = cy - case_floor * scale * persp;
            v[r][i].u = v[r][i].v = 0.0f;
            v[r][i].argb = (uint32_t)((r == 0 ? 0x80 : 0x00) * tint_alpha) << 24;
        }
    PlatVertex out[8 * 3 + 6];
    int n = 0;
    for (int i = 0; i < 4; ++i)
    {
        int j = (i + 1) & 3;
        out[n++] = v[0][i];
        out[n++] = v[0][j];
        out[n++] = v[1][j];
        out[n++] = v[0][i];
        out[n++] = v[1][j];
        out[n++] = v[1][i];
    }
    out[n++] = v[0][0];
    out[n++] = v[0][1];
    out[n++] = v[0][2];
    out[n++] = v[0][0];
    out[n++] = v[0][2];
    out[n++] = v[0][3];
    plat_draw_mesh(NULL, out, n, NULL, 0);
}

/* A sheet of clear plastic in front of a flat part of the case, centred on `centre`, with half-extents `eu` and `ev`
 * (model units) and `normal` out of it: a faint sheen all over and the shine of a light point. The plastic is a mirror,
 * so the glare sits where the light, the plane's normal and the eye line up; it slides across as the case turns or
 * moves over the shelf (the light stays in place on the screen). `sigma_u`, `sigma_v` are the glare's width along each
 * extent: a long streak when one is wide and the other narrow. */
typedef struct
{
    float centre[3], eu[3], ev[3], normal[3];
    float sigma_u, sigma_v, peak, sheen;
    bool on_lid; /* it moves with the lid when it swings open */
} Sheet;

static void draw_sheet(const Sheet *sh, float cx, float cy, float scale, float alpha)
{
    float c3[3], n3[3], u3[3], v3[3];
    float c0[3] = {sh->centre[0], sh->centre[1], sh->centre[2]}, n0[3] = {sh->normal[0], sh->normal[1], sh->normal[2]};
    float u0[3] = {sh->eu[0], sh->eu[1], sh->eu[2]}, v0[3] = {sh->ev[0], sh->ev[1], sh->ev[2]};
    if (sh->on_lid)
    {
        lid_point(sh->centre[0], sh->centre[1], sh->centre[2], &c0[0], &c0[1], &c0[2]);
        lid_vector(sh->normal[0], sh->normal[1], sh->normal[2], &n0[0], &n0[1], &n0[2]);
        lid_vector(sh->eu[0], sh->eu[1], sh->eu[2], &u0[0], &u0[1], &u0[2]);
        lid_vector(sh->ev[0], sh->ev[1], sh->ev[2], &v0[0], &v0[1], &v0[2]);
    }
    turn_point(c0[0], c0[1], c0[2], &c3[0], &c3[1], &c3[2]);
    turn_point(n0[0], n0[1], n0[2], &n3[0], &n3[1], &n3[2]);
    turn_point(u0[0], u0[1], u0[2], &u3[0], &u3[1], &u3[2]);
    turn_point(v0[0], v0[1], v0[2], &v3[0], &v3[1], &v3[2]);
    /* looking away from the camera */
    if (n3[0] * -c3[0] + n3[1] * -c3[1] + n3[2] * (VIEW_DISTANCE - c3[2]) <= 0.0f)
        return;
    const float ul = sqrtf(u3[0] * u3[0] + u3[1] * u3[1] + u3[2] * u3[2]);
    const float vl_ = sqrtf(v3[0] * v3[0] + v3[1] * v3[1] + v3[2] * v3[2]);
    const float uh[3] = {u3[0] / ul, u3[1] / ul, u3[2] / ul}, vh[3] = {v3[0] / vl_, v3[1] / vl_, v3[2] / vl_};
    /* the light, in the case's view space: fixed on the screen, a little above the case's middle, in front of it */
    const float lx = (LIGHT_SCREEN_X - cx) / scale, ly = LIGHT_HEIGHT, lz = LIGHT_DEPTH;
    enum { COLS = 16, ROWS = 12 };
    static PlatVertex grid[(COLS + 1) * (ROWS + 1)];
    for (int j = 0; j <= ROWS; ++j)
        for (int i = 0; i <= COLS; ++i)
        {
            const float a = 2.0f * i / COLS - 1.0f, b = 1.0f - 2.0f * j / ROWS;
            const float px = c3[0] + u3[0] * a + v3[0] * b, py = c3[1] + u3[1] * a + v3[1] * b,
                        pz = c3[2] + u3[2] * a + v3[2] * b;
            float vx = -px, vy = -py, vz = VIEW_DISTANCE - pz; /* to the eye */
            float dx = lx - px, dy = ly - py, dz = lz - pz;    /* to the light */
            float vl = sqrtf(vx * vx + vy * vy + vz * vz), dl = sqrtf(dx * dx + dy * dy + dz * dz);
            float hx = vx / vl + dx / dl, hy = vy / vl + dy / dl, hz = vz / vl + dz / dl;
            float hl = sqrtf(hx * hx + hy * hy + hz * hz);
            hx /= hl;
            hy /= hl;
            hz /= hl;
            /* how far the half-way vector strays from the normal, along each of the sheet's directions */
            const float ex = hx - n3[0], ey = hy - n3[1], ez = hz - n3[2];
            const float du = (ex * uh[0] + ey * uh[1] + ez * uh[2]) / sh->sigma_u;
            const float dv = (ex * vh[0] + ey * vh[1] + ez * vh[2]) / sh->sigma_v;
            const float glare = expf(-(du * du + dv * dv));
            const float soft = 0.03f * expf(-(ex * ex + ey * ey + ez * ez) * 4.0f);
            float al = (glare * sh->peak + soft + sh->sheen) * alpha;
            PlatVertex *q = &grid[j * (COLS + 1) + i];
            float persp = VIEW_DISTANCE / (VIEW_DISTANCE - pz);
            q->x = cx + px * scale * persp + EYE_DX(scale, persp);
            q->y = cy - py * scale * persp;
            q->u = q->v = 0.0f;
            q->argb = (uint32_t)(al > 1.0f ? 255.0f : al * 255.0f) << 24 | 0xffffffu;
        }
    static PlatVertex tris[COLS * ROWS * 6];
    int n = 0;
    for (int j = 0; j < ROWS; ++j)
        for (int i = 0; i < COLS; ++i)
        {
            const PlatVertex *a = &grid[j * (COLS + 1) + i], *b = a + 1, *d = a + (COLS + 1), *e = d + 1;
            if (!((a->argb | b->argb | d->argb | e->argb) >> 24))
                continue;
            tris[n++] = *a;
            tris[n++] = *b;
            tris[n++] = *e;
            tris[n++] = *a;
            tris[n++] = *e;
            tris[n++] = *d;
        }
    if (n)
        plat_draw_mesh(NULL, tris, n, NULL, 0);
}

/* ---- YmirStation: a tall case as a North American Saturn case (not a CD jewel case with its ribbed hinge) ----
 * Down the front, left of the cover, a wide strip of the lid's dark grey plastic, finely ridged: the case is wider by
 * spine_extra there (the model's points left of the cover window move out). Its two sides are white spines with the
 * app's logo at the top (assets/case_spine.png). A square (jewel) case keeps its size, its strip grey plastic too. */
#define SATURN_SPINE_EXTRA 3.3f /* how much wider the front's grey strip is than the jewel case's hinge (model units) */
#define SATURN_RIDGES 22        /* the grey plastic's ridges */
#define SATURN_LEFT_X (-26.7f)  /* the model's points left of this are the case's left edge */

static PlatTexture *spine_tex;
static int spine_state;

static PlatTexture *spine_texture(void)
{
    if (spine_state)
        return spine_tex;
    spine_state = -1;
    char path[512];
    plat_asset_path(path, sizeof(path), "case_spine.png");
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (!rgba)
        return NULL;
    spine_tex = plat_texture_create_mips(rgba, w, h);
    stbi_image_free(rgba);
    spine_state = spine_tex ? 1 : -1;
    return spine_tex;
}

/* a point of the case (stretched, thickened) on the screen, or its image in the table */
static PlatVertex case_vertex(float x, float y, float z, float u, float v, uint32_t argb, const Mirror *mirror, float cx,
                              float cy, float scale)
{
    float px, py, pz;
    turn_point(x, y, z, &px, &py, &pz);
    const float persp = VIEW_DISTANCE / (VIEW_DISTANCE - pz);
    const float height = py - case_floor;
    PlatVertex q = {cx + px * scale * persp + EYE_DX(scale, persp), cy - (mirror ? case_floor - height : py) * scale * persp, u, v, argb};
    if (mirror)
        fade_vertex(&q, mirror, height);
    return q;
}

static uint32_t tinted(uint32_t tint, float k, uint32_t rgb)
{
    const uint32_t lit = shade_color(k, rgb);
    const float tr = ((tint >> 16) & 0xff) / 255.0f, tg = ((tint >> 8) & 0xff) / 255.0f, tb = (tint & 0xff) / 255.0f;
    return (tint & 0xff000000u) | (uint32_t)(((lit >> 16) & 0xff) * tr) << 16 | (uint32_t)(((lit >> 8) & 0xff) * tg) << 8 |
           (uint32_t)((lit & 0xff) * tb);
}

/* the light on a flat face whose outward normal is `n` (in the model), as draw_part lights the case */
static float face_light(float x, float y, float z)
{
    float nx, ny, nz;
    turn_point(x, y, z, &nx, &ny, &nz);
    return 0.62f + 0.38f * fmaxf(nx * -0.36f + ny * 0.50f + nz * 0.79f, 0.0f);
}

/* One side of the case, x = `x` (its outward normal `dir`, -1 left or 1 right): the white spine, the logo at its top.
 * The u of the picture runs from the side's back to its front on the left, front to back on the right, so both read
 * upright. With the lid open, only the tray's part (the lid swings away with its own side). */
static void draw_saturn_spine(float dir, uint32_t tint, const Mirror *mirror, float cx, float cy, float scale)
{
    const float x = dir < 0 ? -case_w * 0.5f - spine_extra - 0.01f : case_w * 0.5f + 0.01f;
    float nx, ny, nz, px, py, pz;
    turn_point(dir, 0.0f, 0.0f, &nx, &ny, &nz);
    turn_point(x, 0.0f, 0.0f, &px, &py, &pz);
    if (nx * -px + ny * -py + nz * (VIEW_DISTANCE - pz) <= 0.0f)
        return;
    const float k = face_light(dir, 0.0f, 0.0f);
    const float y0 = case_floor + (-27.8122f - case_floor) * case_stretch, y1 = case_floor + (27.8122f - case_floor) * case_stretch;
    const float zb = -FRONT_Z * case_thick;
    const float zf = launch_on && launch_open > 0.01f ? 1.3957f * case_thick : FRONT_Z * case_thick;
    const float ub = dir < 0 ? 0.0f : 1.0f, uf = (dir < 0 ? (zf - zb) : (zb - zf)) / (2.0f * FRONT_Z * case_thick) + ub;
    PlatTexture *tex = spine_art ? spine_art : spine_texture(); /* the game's own spine (case3d_case_art), or the app's */
    const uint32_t argb = tinted(tint, k, tex ? 0xffffffu : 0xececf0u);
    /* in small pieces: the renderer maps a picture flat across each triangle (no perspective), so one quad seen at a
     * slant would bend the stripes where its two triangles meet */
    enum { COLS = 4, ROWS = 40 };
    static PlatVertex grid[(COLS + 1) * (ROWS + 1)], tris[COLS * ROWS * 6];
    for (int j = 0; j <= ROWS; ++j)
        for (int i = 0; i <= COLS; ++i)
        {
            const float fu = (float)i / COLS, fv = (float)j / ROWS;
            grid[j * (COLS + 1) + i] = case_vertex(x, y1 + (y0 - y1) * fv, zb + (zf - zb) * fu, ub + (uf - ub) * fu,
                                                   0.002f + 0.996f * fv, /* not into the top row (the logo) at the bottom */
                                                   argb, mirror, cx, cy, scale);
        }
    int n = 0;
    for (int j = 0; j < ROWS; ++j)
        for (int i = 0; i < COLS; ++i)
        {
            const PlatVertex *a = &grid[j * (COLS + 1) + i], *b = a + 1, *d = a + (COLS + 1), *c = d + 1;
            tris[n++] = *a, tris[n++] = *b, tris[n++] = *c, tris[n++] = *a, tris[n++] = *c, tris[n++] = *d;
        }
    plat_draw_mesh(tex, tris, n, NULL, 0);
}

static void draw_saturn_spines(uint32_t tint, const Mirror *mirror, float cx, float cy, float scale)
{
    if (case_stretch <= 1.0f)
        return;
    draw_saturn_spine(-1.0f, tint, mirror, cx, cy, scale);
    draw_saturn_spine(1.0f, tint, mirror, cx, cy, scale);
}

/* the front, left of the cover's window: the lid's dark grey plastic, ridged top to bottom, a light rim at the corner */
static void draw_saturn_front_strip(uint32_t tint, float cx, float cy, float scale, float alpha)
{
    const float x0 = -case_w * 0.5f - spine_extra, x1 = SPINE_EDGE_X, z = FRONT_Z * case_thick + 0.01f;
    const float top = case_floor + case_h * case_stretch, bottom = case_floor;
    const float k = face_light(0.0f, 0.0f, 1.0f);
    const uint32_t a = (uint32_t)(255.0f * alpha) << 24;
    static PlatVertex tris[(SATURN_RIDGES + 2) * 6];
    int n = 0;
    for (int i = 0; i < SATURN_RIDGES; ++i)
    {
        const float l = x0 + (x1 - x0) * i / SATURN_RIDGES, r = x0 + (x1 - x0) * (i + 1) / SATURN_RIDGES;
        const uint32_t c = tinted(tint, k, (i & 1) ? 0x45464bu : 0x393a3fu) & (a | 0xffffffu);
        const PlatVertex q[4] = {case_vertex(l, top, z, 0, 0, c, NULL, cx, cy, scale),
                                 case_vertex(r, top, z, 0, 0, c, NULL, cx, cy, scale),
                                 case_vertex(r, bottom, z, 0, 0, c, NULL, cx, cy, scale),
                                 case_vertex(l, bottom, z, 0, 0, c, NULL, cx, cy, scale)};
        tris[n++] = q[0], tris[n++] = q[1], tris[n++] = q[2], tris[n++] = q[0], tris[n++] = q[2], tris[n++] = q[3];
    }
    /* the clear plastic's rim at the outer corner, and a dark seam against the cover */
    const struct { float l, r; uint32_t c; } bands[2] = {
        {x0, x0 + 0.35f, (uint32_t)(140.0f * alpha) << 24 | 0xcfd3d9u},
        {x1 - 0.25f, x1, (uint32_t)(200.0f * alpha) << 24 | 0x141418u}};
    for (int i = 0; i < 2; ++i)
    {
        const PlatVertex q[4] = {case_vertex(bands[i].l, top, z + 0.005f, 0, 0, bands[i].c, NULL, cx, cy, scale),
                                 case_vertex(bands[i].r, top, z + 0.005f, 0, 0, bands[i].c, NULL, cx, cy, scale),
                                 case_vertex(bands[i].r, bottom, z + 0.005f, 0, 0, bands[i].c, NULL, cx, cy, scale),
                                 case_vertex(bands[i].l, bottom, z + 0.005f, 0, 0, bands[i].c, NULL, cx, cy, scale)};
        tris[n++] = q[0], tris[n++] = q[1], tris[n++] = q[2], tris[n++] = q[0], tris[n++] = q[2], tris[n++] = q[3];
    }
    plat_draw_mesh(NULL, tris, n, NULL, 0);
}

/* The shine over the lid's clear plastic: the long horizontal streak. The sides are left as the example textures have
 * them. */
static void draw_plastic(uint32_t tint, float cx, float cy, float scale, float alpha, bool strip_pass,
                         bool shine_pass)
{
    /* the lid's front runs over the ribbed strip too, flush with it (the model's front plane starts right of it) */
    PlatTexture *strip = hinge_texture();
    float nx, ny, nz;
    turn_point(0.0f, 0.0f, 1.0f, &nx, &ny, &nz);
    /* YmirStation: every case's strip is the Saturn case's grey plastic (a square case's as wide as its hinge was) */
    if (strip_pass && nz > 0.0f && SwanStationPS5_STATION)
        draw_saturn_front_strip(tint, cx, cy, scale, alpha);
    else if (strip_pass && strip && nz > 0.0f)
    {
        /* from the table to the case's top (a tall case's included) */
        const float x0 = -case_w * 0.5f, x1 = SPINE_EDGE_X, z = FRONT_Z * case_thick + 0.01f;
        const float top = case_floor + case_h * case_stretch, bottom = case_floor;
        const float corner[4][2] = {{x0, top}, {x1, top}, {x1, bottom}, {x0, bottom}};
        const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        PlatVertex q[4];
        for (int i = 0; i < 4; ++i)
        {
            float px, py, pz;
            turn_point(corner[i][0], corner[i][1], z, &px, &py, &pz);
            const float persp = VIEW_DISTANCE / (VIEW_DISTANCE - pz);
            q[i] = (PlatVertex){cx + px * scale * persp + EYE_DX(scale, persp), cy - py * scale * persp, uv[i][0], uv[i][1],
                                (uint32_t)(255.0f * alpha) << 24 | 0xffffffu};
        }
        const PlatVertex tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
        plat_draw_mesh(strip, tri, 6, NULL, 0);
    }

    /* the shine of the light point over the lid */
    const float mid = case_floor + case_h * case_stretch * 0.5f; /* the middle of the case (a tall case's higher) */
    const Sheet lid = {{0, mid, FRONT_Z * case_thick + 0.02f}, {case_w * 0.5f, 0, 0}, {0, case_h * case_stretch * 0.5f, 0}, {0, 0, 1},
                       0.90f, 0.24f, 0.08f, 0.0f, true};
    if (shine_pass && lighting_on)
        draw_sheet(&lid, cx, cy, scale, alpha);
}

/* The game's cover under the CD's printed ring: a flat ring on the disc's face, turning with it, showing the middle
 * square of the cover. The CD's own picture (case_disc.png) is drawn over it with that ring cut out. */
static void draw_disc_cover(PlatTexture *cover, uint32_t tint, float cx, float cy, float scale, const Mirror *mirror,
                            float inner)
{
    enum { SEG = 72 };
    int tw = 1, th = 1;
    if (cover)
        plat_texture_size(cover, &tw, &th);
    const float ux = tw > th ? (float)th / tw : 1.0f, uy = th > tw ? (float)tw / th : 1.0f;
    const uint32_t argb = cover ? (tint | 0xff000000u) : (0xff000000u | (part_colors[PART_PROMO] & 0xffffffu));
    const float tr = ((argb >> 16) & 0xff) / 255.0f, tg = ((argb >> 8) & 0xff) / 255.0f, tb = (argb & 0xff) / 255.0f;
    /* the CD's face is lit by the same light as the rest of the inside of the case (it is flat: its normal is the tray's) */
    float nx, ny, nz;
    turn_point(0.0f, 0.0f, 1.0f, &nx, &ny, &nz);
    const float lx = (LIGHT_SCREEN_X - draw_cx) / draw_scale, ly = LIGHT_HEIGHT, lz = LIGHT_DEPTH;
    const float radii[2] = {inner, DISC_R - 0.3f};
    static PlatVertex ring[2][SEG + 1], tris[SEG * 6];
    for (int i = 0; i <= SEG; ++i)
    {
        const float a = 6.2831853f * (float)i / SEG;
        for (int r = 0; r < 2; ++r)
        {
            const float x = DISC_CX + cosf(a) * radii[r], y = DISC_CY + sinf(a) * radii[r];
            float mx, my, mz, px, py, pz;
            disc_point(x, y, DISC_TOP_Z - 0.006f, &mx, &my, &mz);
            turn_point(mx, my, mz, &px, &py, &pz);
            const float persp = VIEW_DISTANCE / (VIEW_DISTANCE - pz);
            const float dx = lx - px, dy = ly - py, dz = lz - pz, dl = sqrtf(dx * dx + dy * dy + dz * dz);
            const float lambert = fmaxf((nx * dx + ny * dy + nz * dz) / dl, 0.0f);
            const float kk = fminf(0.42f + 0.62f * lambert, 1.0f);
            uint32_t alpha_mask = argb & 0xff000000u;
            float mirrored_y = py;
            if (mirror)
            {
                /* its image in the table: the same height below it, fading out with the height */
                const float height = py - case_floor;
                mirrored_y = case_floor - height;
                float fade = 1.0f - height / mirror->reach;
                fade = fade < 0.0f ? 0.0f : fade > 1.0f ? 1.0f : fade;
                alpha_mask = (uint32_t)(((argb >> 24) & 0xff) * mirror->near_a * fade) << 24;
            }
            const uint32_t lit = alpha_mask | (uint32_t)(255.0f * kk * tr) << 16 |
                                 (uint32_t)(255.0f * kk * tg) << 8 | (uint32_t)(255.0f * kk * tb);
            ring[r][i] = (PlatVertex){cx + px * scale * persp + EYE_DX(scale, persp), cy - mirrored_y * scale * persp,
                                      0.5f + (x - DISC_CX) / DISC_R * 0.5f * ux, 0.5f - (y - DISC_CY) / DISC_R * 0.5f * uy,
                                      lit};
        }
    }
    int n = 0;
    for (int i = 0; i < SEG; ++i)
    {
        tris[n++] = ring[0][i];
        tris[n++] = ring[1][i];
        tris[n++] = ring[1][i + 1];
        tris[n++] = ring[0][i];
        tris[n++] = ring[1][i + 1];
        tris[n++] = ring[0][i + 1];
    }
    plat_draw_mesh(cover, tris, n, NULL, 0);
}

/* The CD's metallic shine over its (paper-like) light: a specular highlight where the light bounces to the camera, a little
 * stronger along the light's own axis (the tracks are brushed metal). Blended white (there is no additive blending); the
 * highlight stays where the light puts it, the disc spinning does not move it. */
#define GLOSS_ALPHA 0.30f /* the highlight at its brightest: the share of white over the disc */

static void draw_disc_gloss(uint32_t tint, float cx, float cy, float scale)
{
    enum { SEG = 72, RINGS = 5 };
    const uint32_t tint_a = tint >> 24;
    if (tint_a == 0)
        return;
    float nx, ny, nz;
    turn_point(0.0f, 0.0f, 1.0f, &nx, &ny, &nz);
    const float lx = (LIGHT_SCREEN_X - draw_cx) / draw_scale, ly = LIGHT_HEIGHT, lz = LIGHT_DEPTH;
    float ccx, ccy, ccz;
    turn_point(DISC_CX + disc_dx, DISC_CY + disc_dy, DISC_TOP_Z + disc_dz + disc_lift, &ccx, &ccy, &ccz);
    const float light_angle = atan2f(ly - ccy, lx - ccx);
    static PlatVertex ring[RINGS][SEG + 1], tris[SEG * (RINGS - 1) * 6];
    for (int i = 0; i <= SEG; ++i)
    {
        const float a = 6.2831853f * (float)i / SEG;
        /* brushed: brighter along the light's axis than across it */
        const float along = 0.7f + 0.3f * cosf(2.0f * (a - light_angle));
        for (int r = 0; r < RINGS; ++r)
        {
            const float rad = DISC_HUB + (DISC_R - 0.3f - DISC_HUB) * (float)r / (RINGS - 1);
            const float x = DISC_CX + disc_dx + cosf(a) * rad * disc_scale, y = DISC_CY + disc_dy + sinf(a) * rad * disc_scale;
            float px, py, pz;
            turn_point(x, y, DISC_TOP_Z + disc_dz - 0.012f + disc_lift, &px, &py, &pz);
            const float persp = VIEW_DISTANCE / (VIEW_DISTANCE - pz);
            /* half-way between the light and the camera */
            float hx = (lx - px) / 1.0f, hy = ly - py, hz = lz - pz;
            const float hl = sqrtf(hx * hx + hy * hy + hz * hz);
            hx /= hl, hy /= hl, hz /= hl;
            float vx = -px, vy = -py, vz = VIEW_DISTANCE - pz;
            const float vl = sqrtf(vx * vx + vy * vy + vz * vz);
            hx += vx / vl, hy += vy / vl, hz += vz / vl;
            const float h2 = sqrtf(hx * hx + hy * hy + hz * hz);
            const float nh = h2 > 1e-6f ? fmaxf((nx * hx + ny * hy + nz * hz) / h2, 0.0f) : 0.0f;
            float k = powf(nh, 14.0f) * along * GLOSS_ALPHA;
            k = k > GLOSS_ALPHA ? GLOSS_ALPHA : k;
            const uint32_t ca = (uint32_t)(255.0f * k * tint_a / 255.0f);
            ring[r][i] = (PlatVertex){cx + px * scale * persp + EYE_DX(scale, persp), cy - py * scale * persp, 0.0f, 0.0f,
                                      ca << 24 | 0xffffffu};
        }
    }
    int n = 0;
    for (int i = 0; i < SEG; ++i)
        for (int r = 0; r < RINGS - 1; ++r)
        {
            tris[n++] = ring[r][i];
            tris[n++] = ring[r + 1][i];
            tris[n++] = ring[r + 1][i + 1];
            tris[n++] = ring[r][i];
            tris[n++] = ring[r + 1][i + 1];
            tris[n++] = ring[r][i + 1];
        }
    plat_draw_mesh(NULL, tris, n, NULL, 0);
}

#if 0 /* the disc shader (rainbow spokes), taken out */
/* hue 0..1 (full saturation, a little washed out towards white) to RGB bytes */
static uint32_t rainbow(float hue)
{
    hue -= floorf(hue);
    const float h6 = hue * 6.0f, f = h6 - floorf(h6);
    float r = 0, g = 0, b = 0;
    switch ((int)h6 % 6)
    {
    case 0: r = 1; g = f; break;
    case 1: r = 1 - f; g = 1; break;
    case 2: g = 1; b = f; break;
    case 3: g = 1 - f; b = 1; break;
    case 4: r = f; b = 1; break;
    default: r = 1; b = 1 - f; break;
    }
    const float w = 0.2f; /* washed out */
    return (uint32_t)(255.0f * (r + (1.0f - r) * w)) << 16 | (uint32_t)(255.0f * (g + (1.0f - g) * w)) << 8 |
           (uint32_t)(255.0f * (b + (1.0f - b) * w));
}

/* The disc's shine: a CD's tracks split the light into colours, seen as bright rainbow spokes that run out from the hub
 * towards (and away from) the light. They stay where the light puts them (the disc spinning does not move them) and
 * follow the case as it turns. Drawn as blended colour over the face (there is no additive blending). */
#define SHEEN_ALPHA 0.06f /* the spokes at their brightest: the share of their colour over the disc (a tenth of the first try) */

static void draw_disc_sheen(uint32_t tint, float cx, float cy, float scale)
{
    enum { SEG = 180, RINGS = 3 };
    const uint32_t tint_a = tint >> 24;
    if (tint_a == 0)
        return;
    float ccx, ccy, ccz, nx, ny, nz;
    turn_point(DISC_CX + disc_dx, DISC_CY + disc_dy, DISC_TOP_Z + disc_dz + disc_lift, &ccx, &ccy, &ccz);
    turn_point(0.0f, 0.0f, 1.0f, &nx, &ny, &nz);
    const float lx = (LIGHT_SCREEN_X - draw_cx) / draw_scale - ccx, ly = LIGHT_HEIGHT - ccy, lz = LIGHT_DEPTH - ccz;
    const float ll = sqrtf(lx * lx + ly * ly + lz * lz);
    /* the more the disc faces the light, the brighter the shine */
    const float facing = fminf(0.35f + 0.9f * fmaxf((nx * lx + ny * ly + nz * lz) / ll, 0.0f), 1.0f);
    const float light_angle = atan2f(ly, lx);
    const float radii[RINGS] = {DISC_HUB + 0.5f, 0.5f * (DISC_HUB + DISC_R), DISC_R - 0.3f};
    const float radial[RINGS] = {0.25f, 1.0f, 0.7f}; /* fades near the hub, strong in the middle */
    static PlatVertex ring[RINGS][SEG + 1], tris[SEG * (RINGS - 1) * 6];
    for (int i = 0; i <= SEG; ++i)
    {
        const float a = 6.2831853f * (float)i / SEG;
        /* the angle from the light's spoke (it runs both ways), and from a weaker second pair */
        float d1 = fmodf(a - light_angle + 9.42477796f, 3.14159265f) - 1.57079633f; /* -pi/2..pi/2 about the spoke */
        float d2 = fmodf(a - light_angle - 1.0f + 9.42477796f, 3.14159265f) - 1.57079633f;
        const float w1 = 0.22f, w2 = 0.16f;
        const float s1 = expf(-(d1 * d1) / (w1 * w1)), s2 = 0.45f * expf(-(d2 * d2) / (w2 * w2));
        const float spoke = s1 > s2 ? s1 : s2;
        const float hue_t = s1 >= s2 ? d1 / w1 : d2 / w2; /* the colour runs across the spoke */
        const uint32_t rgb = rainbow(0.9f + 0.28f * hue_t);
        for (int r = 0; r < RINGS; ++r)
        {
            const float x = DISC_CX + disc_dx + cosf(a) * radii[r] * disc_scale, y = DISC_CY + disc_dy + sinf(a) * radii[r] * disc_scale;
            float px, py, pz;
            turn_point(x, y, DISC_TOP_Z + disc_dz - 0.012f + disc_lift, &px, &py, &pz);
            const float persp = VIEW_DISTANCE / (VIEW_DISTANCE - pz);
            float k = SHEEN_ALPHA * spoke * radial[r] * facing;
            k = k > SHEEN_ALPHA ? SHEEN_ALPHA : k;
            const uint32_t ca = (uint32_t)(255.0f * k * tint_a / 255.0f);
            ring[r][i] = (PlatVertex){cx + px * scale * persp + EYE_DX(scale, persp), cy - py * scale * persp, 0.0f, 0.0f,
                                      ca << 24 | rgb};
        }
    }
    int n = 0;
    for (int i = 0; i < SEG; ++i)
        for (int r = 0; r < RINGS - 1; ++r)
        {
            tris[n++] = ring[r][i];
            tris[n++] = ring[r + 1][i];
            tris[n++] = ring[r + 1][i + 1];
            tris[n++] = ring[r][i];
            tris[n++] = ring[r + 1][i + 1];
            tris[n++] = ring[r][i + 1];
        }
    plat_draw_mesh(NULL, tris, n, NULL, 0);
}
#endif

/* TurboStation: the HuCard that comes out of the case (assets/case_hucard.png: a generic card, its label the game's cover
 * at the top), flat on the tray, moved and grown as the CD would be but never spun */
static PlatTexture *hucard_tex;
static int hucard_state;

/* The part of a w x h frame a picture fills whole, in its own shape, centred: its half width and half height */
static void fit_in(PlatTexture *tex, float w, float h, float *hw, float *hh)
{
    int tw = 1, th = 1;
    plat_texture_size(tex, &tw, &th);
    const float ia = (float)tw / (float)(th > 0 ? th : 1);
    if (ia > w / h)
        *hw = w * 0.5f, *hh = w / ia * 0.5f;
    else
        *hh = h * 0.5f, *hw = h * ia * 0.5f;
}

/* The middle of a picture that fills a w x h frame, cropped to its shape: its u and v ranges */
static void fill_uv(PlatTexture *tex, float w, float h, float uv[4])
{
    int tw = 1, th = 1;
    plat_texture_size(tex, &tw, &th);
    const float ia = (float)tw / (float)(th > 0 ? th : 1), fa = w / h;
    uv[0] = 0.0f, uv[1] = 0.0f, uv[2] = 1.0f, uv[3] = 1.0f;
    if (ia > fa)
        uv[0] = 0.5f - 0.5f * fa / ia, uv[2] = 0.5f + 0.5f * fa / ia;
    else
        uv[1] = 0.5f - 0.5f * ia / fa, uv[3] = 0.5f + 0.5f * ia / fa;
}

/* A picture on a flat part of the case, its corner `o` and its edges `eu` (the picture's u) and `ev` (its v), in the
 * case's (stretched, thickened) units, drawn when its outward normal `n` faces the camera; in small pieces, as the
 * Saturn spine is (the renderer maps a picture flat across each triangle) */
static void case_picture(PlatTexture *tex, const float o[3], const float eu[3], const float ev[3], const float uv[4],
                         const float n[3], uint32_t tint, float cx, float cy, float scale)
{
    float px, py, pz, nx, ny, nz;
    turn_point(o[0] + eu[0] * 0.5f + ev[0] * 0.5f, o[1] + eu[1] * 0.5f + ev[1] * 0.5f, o[2] + eu[2] * 0.5f + ev[2] * 0.5f,
               &px, &py, &pz);
    turn_point(n[0], n[1], n[2], &nx, &ny, &nz);
    if (nx * -px + ny * -py + nz * (VIEW_DISTANCE - pz) <= 0.0f)
        return;
    const uint32_t argb = tinted(tint, face_light(n[0], n[1], n[2]), 0xffffffu);
    enum { COLS = 6, ROWS = 12 };
    static PlatVertex grid[(COLS + 1) * (ROWS + 1)], tris[COLS * ROWS * 6];
    for (int j = 0; j <= ROWS; ++j)
        for (int i = 0; i <= COLS; ++i)
        {
            const float fu = (float)i / COLS, fv = (float)j / ROWS;
            grid[j * (COLS + 1) + i] =
                case_vertex(o[0] + eu[0] * fu + ev[0] * fv, o[1] + eu[1] * fu + ev[1] * fv, o[2] + eu[2] * fu + ev[2] * fv,
                            uv[0] + (uv[2] - uv[0]) * fu, uv[1] + (uv[3] - uv[1]) * fv, argb, NULL, cx, cy, scale);
        }
    int k = 0;
    for (int j = 0; j < ROWS; ++j)
        for (int i = 0; i < COLS; ++i)
        {
            const PlatVertex *a = &grid[j * (COLS + 1) + i], *b = a + 1, *d = a + (COLS + 1), *e = d + 1;
            tris[k++] = *a, tris[k++] = *b, tris[k++] = *e, tris[k++] = *a, tris[k++] = *e, tris[k++] = *d;
        }
    plat_draw_mesh(tex, tris, k, NULL, 0);
}

/* The jewel case's own back and spine pictures (case3d_case_art) over its printed back sheet and spine card: where the
 * model's case_back.jpg puts them (its back sheet 156..1078 x 13..741 and its spine card 1099..1146 x 10..745 of 1280 x
 * 754, mapped on the model's back at z -1.886 and its left side at x -31.57) */
static void jewel_case_art(uint32_t tint, float cx, float cy, float scale)
{
    const float y_top = case_floor + (26.88f - case_floor) * case_stretch, y_bottom = case_floor + (-26.88f - case_floor) * case_stretch;
    if (back_art)
    {
        /* seen from behind, the picture's left is the case's right (x +) */
        const float xl = 30.81f, xr = -30.53f - spine_extra, z = -1.8857f * case_thick - 0.03f;
        const float o[3] = {xl, y_top, z}, eu[3] = {xr - xl, 0, 0}, ev[3] = {0, y_bottom - y_top, 0}, n[3] = {0, 0, -1};
        float uv[4];
        fill_uv(back_art, xl - xr, y_top - y_bottom, uv);
        case_picture(back_art, o, eu, ev, uv, n, tint, cx, cy, scale);
    }
    if (spine_art && spine_extra == 0.0f) /* (a tall case's sides are draw_saturn_spine's) */
    {
        const float yt = case_floor + (27.10f - case_floor) * case_stretch, yb = case_floor + (-27.18f - case_floor) * case_stretch;
        const float x = -31.572f - 0.03f, zb = -1.585f * case_thick, zf = 0.890f * case_thick;
        /* seen from the left, the picture's left is the case's back (z -) */
        const float o[3] = {x, yt, zb}, eu[3] = {0, 0, zf - zb}, ev[3] = {0, yb - yt, 0}, n[3] = {-1, 0, 0};
        const float uv[4] = {0.0f, 0.0f, 1.0f, 1.0f}; /* a spine whole, top to bottom (a scan's shape is near enough) */
        case_picture(spine_art, o, eu, ev, uv, n, tint, cx, cy, scale);
        /* the insert's other end shows on the right side too (the model's spine card is on both): seen from the
         * right, the picture's left is the case's front */
        const float xr = case_w * 0.5f + 0.03f;
        const float o2[3] = {xr, yt, zf}, eu2[3] = {0, 0, zb - zf}, n2[3] = {1, 0, 0};
        case_picture(spine_art, o2, eu2, ev, uv, n2, tint, cx, cy, scale);
    }
}

static void draw_hucard(PlatTexture *cover, uint32_t tint, float cx, float cy, float scale)
{
    if (disc_art)
    {
        /* the HuCard's own scan, flat where the card would be */
        float hw, hh;
        fit_in(disc_art, HUCARD_W, HUCARD_H, &hw, &hh);
        const uint32_t argb = tinted(tint, face_light(0.0f, 0.0f, 1.0f), 0xffffffu);
        const float corners[4][4] = {{DISC_CX - hw, DISC_CY + hh, 0, 0}, {DISC_CX + hw, DISC_CY + hh, 1, 0},
                                     {DISC_CX + hw, DISC_CY - hh, 1, 1}, {DISC_CX - hw, DISC_CY - hh, 0, 1}};
        PlatVertex q[4];
        for (int i = 0; i < 4; ++i)
        {
            float mx, my, mz;
            disc_point(corners[i][0], corners[i][1], DISC_TOP_Z, &mx, &my, &mz);
            q[i] = case_vertex(mx, my, mz, corners[i][2], corners[i][3], argb, NULL, cx, cy, scale);
        }
        const PlatVertex tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
        plat_draw_mesh(disc_art, tri, 6, NULL, 0);
        return;
    }
    if (!hucard_state)
    {
        hucard_state = -1;
        char path[512];
        plat_asset_path(path, sizeof(path), "case_hucard.png");
        int w = 0, h = 0, comp = 0;
        unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
        if (rgba)
        {
            hucard_tex = plat_texture_create_mips(rgba, w, h);
            stbi_image_free(rgba);
            hucard_state = hucard_tex ? 1 : -1;
        }
    }
    const float k = face_light(0.0f, 0.0f, 1.0f);
    const uint32_t argb = tinted(tint, k, 0xffffffu);
    /* the card, then its label: the cover's middle in the label's frame (the card picture's top 9% to 62%) */
    const float x0 = DISC_CX - HUCARD_W * 0.5f, x1 = DISC_CX + HUCARD_W * 0.5f;
    const float y0 = DISC_CY - HUCARD_H * 0.5f, y1 = DISC_CY + HUCARD_H * 0.5f;
    const float layers[2][4] = {{x0, x1, y0, y1},
                                {x0 + HUCARD_W * 0.09f, x1 - HUCARD_W * 0.09f, y1 - HUCARD_H * 0.62f, y1 - HUCARD_H * 0.09f}};
    for (int l = 0; l < 2; ++l)
    {
        PlatTexture *tex = l == 0 ? (hucard_state > 0 ? hucard_tex : NULL) : cover;
        if (l == 1 && !cover)
            break;
        float u0 = 0, u1 = 1, v0 = 0, v1 = 1;
        if (l == 1)
        {
            /* the cover's middle, as wide as the label's shape allows */
            int tw = 1, th = 1;
            plat_texture_size(cover, &tw, &th);
            const float lw = layers[1][1] - layers[1][0], lh = layers[1][3] - layers[1][2];
            const float fit = fmaxf(lw / (float)tw, lh / (float)th);
            const float cu = lw / ((float)tw * fit), cv = lh / ((float)th * fit);
            u0 = 0.5f - 0.5f * cu, u1 = 0.5f + 0.5f * cu, v0 = 0.5f - 0.5f * cv, v1 = 0.5f + 0.5f * cv;
        }
        const float z = DISC_TOP_Z + 0.02f * (float)l;
        const float corners[4][4] = {{layers[l][0], layers[l][3], u0, v0}, {layers[l][1], layers[l][3], u1, v0},
                                     {layers[l][1], layers[l][2], u1, v1}, {layers[l][0], layers[l][2], u0, v1}};
        PlatVertex q[4];
        for (int i = 0; i < 4; ++i)
        {
            float mx, my, mz;
            disc_point(corners[i][0], corners[i][1], z, &mx, &my, &mz);
            q[i] = case_vertex(mx, my, mz, corners[i][2], corners[i][3], tex || l ? argb : tinted(tint, k, 0xc8ccd2u),
                               NULL, cx, cy, scale);
        }
        const PlatVertex tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
        plat_draw_mesh(tex, tri, 6, NULL, 0);
    }
}

/* MegaStation: the cartridge that comes out of the snap case (assets/case_cart_md.png, case_cart_32x.png: a generic
 * cartridge, its label the game's cover), a box CART_T deep lying in the case's recess, moved and grown as the CD would
 * be but never spun. Its sizes in model units (a Mega Drive cartridge is 110 x 134 x 20 mm, a 32X one taller). */
#define CART_T 7.5f
static const struct
{
    float w, h;
    float label[4]; /* the label's frame on the picture: left, right, top, bottom (0..1, from the picture's top) */
    const char *file;
} CARTS[3] = {{49.0f, 59.5f, {0.075f, 0.925f, 0.215f, 0.935f}, "case_cart_md.png"},
              {49.0f, 67.0f, {0.075f, 0.925f, 0.285f, 0.945f}, "case_cart_32x.png"},
              /* StereoStation: a Master System cartridge, about 124 x 84 mm, its label across its top */
              {55.1f, 37.3f, {0.035f, 0.965f, 0.035f, 0.300f}, "case_cart_sms.png"}};
static PlatTexture *cart_tex[3];
static int cart_state[3];

/* the cartridge's kind (CARTS): 0 Mega Drive, 1 32X, 2 Master System */
static int cart_kind(void)
{
    return cart == 2 ? 1 : cart == 3 ? 2 : 0;
}

/* a Mega Drive or 32X cartridge lies on its side in its snap case; a Master System one, wider than high, stands */
static bool cart_turned(void)
{
    return cart_kind() < 2;
}

/* the cartridge in its snap case: as wide as the case allows (lying on its side, its height across the case) */
static float cart_lying_scale(void)
{
    const int k = cart_kind();
    return fminf(1.0f, (SNAP_CASE_W - 5.0f) / ((cart_turned() ? CARTS[k].h : CARTS[k].w) + 3.2f));
}

/* a quad of the cartridge (model units, before disc_point), `normal` out of it: drawn when it faces the camera (the
 * cartridge is moved and grown, never turned, so its normals stay as they are) */
static void cart_quad(PlatTexture *tex, const float p[4][3], const float uv[4][2], const float normal[3], uint32_t argb,
                      float cx, float cy, float scale)
{
    PlatVertex q[4];
    float tp[4][3];
    for (int i = 0; i < 4; ++i)
    {
        disc_point(p[i][0], p[i][1], p[i][2], &tp[i][0], &tp[i][1], &tp[i][2]);
        q[i] = case_vertex(tp[i][0], tp[i][1], tp[i][2], uv[i][0], uv[i][1], argb, NULL, cx, cy, scale);
    }
    float n[3], c0[3];
    turn_point(normal[0], normal[1], normal[2], &n[0], &n[1], &n[2]);
    turn_point(tp[0][0], tp[0][1], tp[0][2], &c0[0], &c0[1], &c0[2]);
    if (n[0] * -c0[0] + n[1] * -c0[1] + n[2] * (VIEW_DISTANCE - c0[2]) <= 0.0f)
        return;
    const PlatVertex tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
    plat_draw_mesh(tex, tri, 6, NULL, 0);
}

/* The cartridges' outlines, as the real ones are shaped (their pictures are cut to the same outlines:
 * tools/make-ymirstation-case-textures.py, cart_outline): points (u across, v down, 0..1 of the picture) going clockwise
 * from the top left. 0 a Mega Drive / Genesis cartridge (its top a low arch), 1 a 32X one (a higher arch), 2 a North
 * American Super Nintendo one (a wider top, stepping in to the part that goes into the console), 3 a Super Famicom one
 * (its top corners well rounded); `aspect` the cartridge's height over its width. */
enum { CART_OUTLINE_MAX = 32 };
typedef struct
{
    float u, v;
} CartPt;

static int cart_outline(int type, float aspect, CartPt *out)
{
    int n = 0;
    if (type == 0 || type == 1)
    {
        const float arch = type == 0 ? 0.035f : 0.075f; /* the arch, in the picture's height */
        for (int i = 0; i <= 12; ++i)
        {
            const float u = i / 12.0f, x = 2.0f * u - 1.0f;
            out[n++] = (CartPt){u, arch * x * x};
        }
        out[n++] = (CartPt){1.0f, 0.975f};
        out[n++] = (CartPt){0.975f, 1.0f};
        out[n++] = (CartPt){0.025f, 1.0f};
        out[n++] = (CartPt){0.0f, 0.975f};
        return n;
    }
    if (type == 2)
    {
        static const CartPt snes[] = {{0.02f, 0.0f},  {0.98f, 0.0f},  {1.0f, 0.03f},   {1.0f, 0.56f},  {0.965f, 0.62f},
                                      {0.965f, 1.0f}, {0.035f, 1.0f}, {0.035f, 0.62f}, {0.0f, 0.56f},  {0.0f, 0.03f}};
        for (size_t i = 0; i < sizeof(snes) / sizeof(snes[0]); ++i)
            out[n++] = snes[i];
        return n;
    }
    if (type == 4)
    {
        /* StereoStation's: square, its corners cut a little */
        static const CartPt sq[] = {{0.02f, 0.0f}, {0.98f, 0.0f}, {1.0f, 0.02f}, {1.0f, 0.98f},
                                    {0.98f, 1.0f}, {0.02f, 1.0f}, {0.0f, 0.98f}, {0.0f, 0.02f}};
        for (size_t i = 0; i < sizeof(sq) / sizeof(sq[0]); ++i)
            out[n++] = sq[i];
        return n;
    }
    /* the Super Famicom's: round top corners (a sixth of its width), a square bottom */
    const float r = 0.17f, rv = r / aspect;
    for (int i = 0; i <= 6; ++i)
    {
        const float a = 3.14159265f * (1.0f + 0.5f * i / 6.0f); /* from the left side up over the corner */
        out[n++] = (CartPt){r + r * cosf(a), rv + rv * sinf(a)};
    }
    for (int i = 0; i <= 6; ++i)
    {
        const float a = 3.14159265f * (1.5f + 0.5f * i / 6.0f);
        out[n++] = (CartPt){1.0f - r + r * cosf(a), rv + rv * sinf(a)};
    }
    out[n++] = (CartPt){1.0f, 1.0f};
    out[n++] = (CartPt){0.0f, 1.0f};
    return n;
}

static void dvd_poly(const float (*p)[3], int n, const float normal[3], bool lid, uint32_t rgb, uint32_t tint,
                     const Mirror *mirror, float cx, float cy, float scale);

/* the sides round a cartridge's outline: a strip from its front (zt) to its back (zb), each piece facing out of it.
 * `rgb`: the plastic; dvd: lit and drawn as the box's (dvd_poly), else as the snap case's cartridge (cart_quad). */
static void cart_sides(int type, float aspect, float x0, float y1, float w, float h, float zb, float zt, uint32_t rgb,
                       bool dvd, uint32_t tint, float cx, float cy, float scale)
{
    CartPt o[CART_OUTLINE_MAX];
    const int n = cart_outline(type, aspect, o);
    static const float none[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
    for (int i = 0; i < n; ++i)
    {
        const CartPt a = o[i], b = o[(i + 1) % n];
        const float ax = x0 + a.u * w, ay = y1 - a.v * h, bx = x0 + b.u * w, by = y1 - b.v * h;
        float dx = bx - ax, dy = by - ay;
        const float len = sqrtf(dx * dx + dy * dy);
        if (len < 1e-4f)
            continue;
        const float nrm[3] = {-dy / len, dx / len, 0.0f}; /* clockwise with y up: out of it */
        const float q[4][3] = {{ax, ay, zt}, {bx, by, zt}, {bx, by, zb}, {ax, ay, zb}};
        if (dvd)
            dvd_poly(q, 4, nrm, false, rgb, tint, NULL, cx, cy, scale);
        else
            cart_quad(NULL, q, none, nrm, tinted(tint, face_light(nrm[0], nrm[1], nrm[2]), rgb), cx, cy, scale);
    }
}

static void draw_cartridge(PlatTexture *cover, uint32_t tint, float cx, float cy, float scale)
{
    const int k = cart_kind();
    if (!cart_state[k])
    {
        cart_state[k] = -1;
        char path[512];
        plat_asset_path(path, sizeof(path), CARTS[k].file);
        int w = 0, h = 0, comp = 0;
        unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
        if (rgba)
        {
            cart_tex[k] = plat_texture_create_mips(rgba, w, h);
            stbi_image_free(rgba);
            cart_state[k] = cart_tex[k] ? 1 : -1;
        }
        SwanStationPS5_log("case3d: %s %s", CARTS[k].file, cart_state[k] > 0 ? "ready" : "missing");
    }
    const float w = CARTS[k].w, h = CARTS[k].h;
    const float x0 = DISC_CX - w * 0.5f, x1 = DISC_CX + w * 0.5f, y0 = DISC_CY - h * 0.5f, y1 = DISC_CY + h * 0.5f;
    const float zb = DISC_BED_Z, zt = DISC_BED_Z + CART_T;
    if (disc_art)
    {
        /* the cartridge's own picture (its scan, its background clear), flat at the cartridge's front, in its shape */
        float hw, hh;
        fit_in(disc_art, w, h, &hw, &hh);
        const uint32_t argb = tinted(tint, face_light(0.0f, 0.0f, 1.0f), 0xffffffu);
        const float p[4][3] = {{DISC_CX - hw, DISC_CY + hh, zt}, {DISC_CX - hw, DISC_CY - hh, zt},
                               {DISC_CX + hw, DISC_CY - hh, zt}, {DISC_CX + hw, DISC_CY + hh, zt}};
        const float puv[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}}, pup[3] = {0, 0, 1};
        cart_quad(disc_art, p, puv, pup, argb, cx, cy, scale);
        return;
    }
    /* its sides: black plastic round its outline (the arched top), lit by their facing */
    cart_sides(k == 2 ? 4 : k, h / w, x0, y1, w, h, zb, zt, 0x16171bu, false, tint, cx, cy, scale);
    /* its front: the cartridge's picture, then the cover in the label's frame (its middle, as wide as the label allows) */
    const uint32_t argb = tinted(tint, face_light(0.0f, 0.0f, 1.0f), 0xffffffu);
    const float front[4][3] = {{x0, y1, zt}, {x0, y0, zt}, {x1, y0, zt}, {x1, y1, zt}};
    const float uv[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}}, up[3] = {0, 0, 1};
    cart_quad(cart_state[k] > 0 ? cart_tex[k] : NULL, front, uv, up,
              cart_state[k] > 0 ? argb : tinted(tint, face_light(0.0f, 0.0f, 1.0f), 0x1e1f24u), cx, cy, scale);
    if (!cover)
        return;
    const float *L = CARTS[k].label;
    const float lx0 = x0 + w * L[0], lx1 = x0 + w * L[1], ly1 = y1 - h * L[2], ly0 = y1 - h * L[3];
    int tw = 1, th = 1;
    plat_texture_size(cover, &tw, &th);
    const float lw = lx1 - lx0, lh = ly1 - ly0, fit = fmaxf(lw / (float)tw, lh / (float)th);
    const float cu = lw / ((float)tw * fit), cv = lh / ((float)th * fit);
    const float u0 = 0.5f - 0.5f * cu, u1 = 0.5f + 0.5f * cu, v0 = 0.5f - 0.5f * cv, v1 = 0.5f + 0.5f * cv;
    const float label[4][3] = {{lx0, ly1, zt + 0.03f}, {lx0, ly0, zt + 0.03f}, {lx1, ly0, zt + 0.03f}, {lx1, ly1, zt + 0.03f}};
    const float luv[4][2] = {{u0, v0}, {u0, v1}, {u1, v1}, {u1, v0}};
    cart_quad(cover, label, luv, up, argb, cx, cy, scale);
}

/* The CD: its silver back, then its face: the disc's own scan when there is one (case3d_disc_art: the whole face, the
 * hole in the middle left out), else the game's cover under the CD's printed ring (case_disc.png) */
#define DISC_HOLE (DISC_R * 0.125f) /* a CD's hole: 15 of its 120 mm */

static void draw_cd(const Pt *pts, PlatTexture *cover, uint32_t tint, float cx, float cy, float scale,
                    const Mirror *mirror, bool gloss)
{
    if (disc_hidden)
        return;
    draw_part(PART_DISC_BOTTOM, pts, cover, tint, mirror);
    if (disc_art)
    {
        draw_disc_cover(disc_art, tint, cx, cy, scale, mirror, DISC_HOLE);
        if (gloss)
            draw_disc_gloss(tint, cx, cy, scale);
        return;
    }
    draw_disc_cover(cover, tint, cx, cy, scale, mirror, DISC_HUB);
    if (gloss)
        draw_disc_gloss(tint, cx, cy, scale);
    draw_part(PART_DISC_TOP, pts, cover, tint, mirror);
}

static void draw_disc(const Pt *pts, PlatTexture *cover, uint32_t tint, float cx, float cy, float scale)
{
    if (disc_hidden) /* its scan is on its way: not the drawn one first */
        return;
    if (cart)
    {
        draw_cartridge(cover, tint, cx, cy, scale);
        return;
    }
    if (hucard)
    {
        draw_hucard(cover, tint, cx, cy, scale);
        return;
    }
    draw_cd(pts, cover, tint, cx, cy, scale, NULL, true);
}

/* ---- The DVD case (case3d_style 1) ---- */

static PlatTexture *dvd_spine_tex;
static int dvd_spine_state;

static PlatTexture *dvd_spine_texture(void)
{
    if (dvd_spine_state)
        return dvd_spine_tex;
    dvd_spine_state = -1;
    char path[512];
    plat_asset_path(path, sizeof(path), "case_dvd_spine.png");
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (!rgba)
        return NULL;
    dvd_spine_tex = plat_texture_create_mips(rgba, w, h);
    stbi_image_free(rgba);
    dvd_spine_state = dvd_spine_tex ? 1 : -1;
    return dvd_spine_tex;
}

/* the case's outline, its corners rounded, `inset` in from its edge: counter-clockwise seen from the front */
enum { DVD_CORNER_SEG = 6, DVD_OUTLINE = 4 * (DVD_CORNER_SEG + 1) };
static void dvd_outline(float out[DVD_OUTLINE][2], float inset)
{
    const float x0 = -DVD_W * 0.5f + inset, x1 = DVD_W * 0.5f - inset;
    const float y0 = case_floor + inset, y1 = case_floor + DVD_H - inset;
    const float r = fmaxf(DVD_CORNER - inset, 0.3f);
    const float centres[4][2] = {{x1 - r, y1 - r}, {x0 + r, y1 - r}, {x0 + r, y0 + r}, {x1 - r, y0 + r}};
    int n = 0;
    for (int c = 0; c < 4; ++c)
        for (int i = 0; i <= DVD_CORNER_SEG; ++i)
        {
            const float a = 1.5707963f * ((float)c + (float)i / DVD_CORNER_SEG);
            out[n][0] = centres[c][0] + cosf(a) * r;
            out[n][1] = centres[c][1] + sinf(a) * r;
            ++n;
        }
}

/* a point of the case: the front half (`lid`) swung open on the spine */
static void dvd_point(float x, float y, float z, bool lid, float *ox, float *oy, float *oz)
{
    if (lid)
        lid_point(x, y, z, ox, oy, oz);
    else
        *ox = x, *oy = y, *oz = z;
}

/* whether a face through `p` with normal `n` (the case's, before the turn) faces the camera, in the image in the table
 * too (its points and normals turned over the table) */
static bool dvd_facing(const float p[3], const float n[3], bool lid, const Mirror *mirror)
{
    float mp[3], mn[3], tp[3], tn[3];
    dvd_point(p[0], p[1], p[2], lid, &mp[0], &mp[1], &mp[2]);
    if (lid)
        lid_vector(n[0], n[1], n[2], &mn[0], &mn[1], &mn[2]);
    else
        mn[0] = n[0], mn[1] = n[1], mn[2] = n[2];
    turn_point(mp[0], mp[1], mp[2], &tp[0], &tp[1], &tp[2]);
    turn_point(mn[0], mn[1], mn[2], &tn[0], &tn[1], &tn[2]);
    if (mirror)
        tp[1] = 2.0f * case_floor - tp[1], tn[1] = -tn[1];
    return tn[0] * -tp[0] + tn[1] * -tp[1] + tn[2] * (VIEW_DISTANCE - tp[2]) > 0.0f;
}

/* the light on a face with normal `n` (the lid's turned with it) */
static float dvd_light(const float n[3], bool lid)
{
    float m[3] = {n[0], n[1], n[2]};
    if (lid)
        lid_vector(n[0], n[1], n[2], &m[0], &m[1], &m[2]);
    return face_light(m[0], m[1], m[2]);
}

/* a flat polygon of one colour (convex, its points in order), drawn when it faces the camera */
static void dvd_poly(const float (*p)[3], int n, const float normal[3], bool lid, uint32_t rgb, uint32_t tint,
                     const Mirror *mirror, float cx, float cy, float scale)
{
    if (n < 3 || !dvd_facing(p[0], normal, lid, mirror))
        return;
    const uint32_t argb = tinted(tint, dvd_light(normal, lid), rgb);
    static PlatVertex tris[(DVD_OUTLINE + 8) * 3];
    PlatVertex first = {0}, prev = {0};
    int t = 0;
    for (int i = 0; i < n && t + 3 <= (int)(sizeof(tris) / sizeof(tris[0])); ++i)
    {
        float x, y, z;
        dvd_point(p[i][0], p[i][1], p[i][2], lid, &x, &y, &z);
        const PlatVertex v = case_vertex(x, y, z, 0.0f, 0.0f, argb, mirror, cx, cy, scale);
        if (i == 0)
            first = v;
        else if (i >= 2)
            tris[t++] = first, tris[t++] = prev, tris[t++] = v;
        prev = v;
    }
    plat_draw_mesh(NULL, tris, t, NULL, 0);
}

/* a picture on a flat rectangle from `o` along `eu` and `ev` (u0..u1, v0..v1 of `tex`), in small pieces (the renderer
 * maps a picture flat across each triangle: one quad at a slant would bend it) */
static void dvd_picture(PlatTexture *tex, const float o[3], const float eu[3], const float ev[3], float u0, float v0,
                        float u1, float v1, const float normal[3], bool lid, uint32_t argb, const Mirror *mirror,
                        float cx, float cy, float scale)
{
    if (!dvd_facing(o, normal, lid, mirror))
        return;
    enum { COLS = 8, ROWS = 12 };
    static PlatVertex grid[(COLS + 1) * (ROWS + 1)], tris[COLS * ROWS * 6];
    for (int j = 0; j <= ROWS; ++j)
        for (int i = 0; i <= COLS; ++i)
        {
            const float fu = (float)i / COLS, fv = (float)j / ROWS;
            float x, y, z;
            dvd_point(o[0] + eu[0] * fu + ev[0] * fv, o[1] + eu[1] * fu + ev[1] * fv, o[2] + eu[2] * fu + ev[2] * fv, lid,
                      &x, &y, &z);
            grid[j * (COLS + 1) + i] = case_vertex(x, y, z, u0 + (u1 - u0) * fu, v0 + (v1 - v0) * fv, argb, mirror, cx, cy,
                                                   scale);
        }
    int n = 0;
    for (int j = 0; j < ROWS; ++j)
        for (int i = 0; i < COLS; ++i)
        {
            const PlatVertex *a = &grid[j * (COLS + 1) + i], *b = a + 1, *d = a + (COLS + 1), *e = d + 1;
            tris[n++] = *a, tris[n++] = *b, tris[n++] = *e, tris[n++] = *a, tris[n++] = *e, tris[n++] = *d;
        }
    plat_draw_mesh(tex, tris, n, NULL, 0);
}

/* the walls round one half, from z0 to z1: black plastic, the spine's straight part (down the left) its picture */
static void dvd_walls(float z0, float z1, bool lid, float spine_u0, float spine_u1, uint32_t tint, const Mirror *mirror,
                      float cx, float cy, float scale)
{
    float out[DVD_OUTLINE][2];
    dvd_outline(out, 0.0f);
    PlatTexture *spine = spine_art ? spine_art : dvd_spine_texture(); /* the game's own (case3d_case_art), or the app's */
    for (int i = 0; i < DVD_OUTLINE; ++i)
    {
        const float *a = out[i], *b = out[(i + 1) % DVD_OUTLINE];
        const float dx = b[0] - a[0], dy = b[1] - a[1], len = sqrtf(dx * dx + dy * dy);
        if (len < 1e-4f)
            continue;
        const float n[3] = {dy / len, -dx / len, 0.0f};
        const bool is_spine = n[0] < -0.99f && len > 10.0f;
        if (is_spine && spine)
        {
            /* the picture: the spine read top to bottom, the case's back (z0) at its left */
            const float o[3] = {a[0], a[1], z0}, eu[3] = {0, 0, z1 - z0}, ev[3] = {0, b[1] - a[1], 0};
            dvd_picture(spine, o, eu, ev, spine_u0, 0.0f, spine_u1, 1.0f, n, lid,
                        tinted(tint, dvd_light(n, lid), 0xffffffu), mirror, cx, cy, scale);
            continue;
        }
        const float q[4][3] = {{a[0], a[1], z0}, {b[0], b[1], z0}, {b[0], b[1], z1}, {a[0], a[1], z1}};
        dvd_poly(q, 4, n, lid, 0x1b1c20u, tint, mirror, cx, cy, scale);
    }
}

/* a flat outline (the case's, `inset` in) at depth z, its normal `nz` (1 the front, -1 the back) */
static void dvd_face(float inset, float z, float nz, bool lid, uint32_t rgb, uint32_t tint, const Mirror *mirror,
                     float cx, float cy, float scale)
{
    float out[DVD_OUTLINE][2], p[DVD_OUTLINE][3];
    dvd_outline(out, inset);
    for (int i = 0; i < DVD_OUTLINE; ++i)
    {
        const int k = nz > 0.0f ? i : DVD_OUTLINE - 1 - i; /* counter-clockwise from the side it faces */
        p[i][0] = out[k][0], p[i][1] = out[k][1], p[i][2] = z;
    }
    const float n[3] = {0.0f, 0.0f, nz};
    dvd_poly((const float(*)[3])p, DVD_OUTLINE, n, lid, rgb, tint, mirror, cx, cy, scale);
}

/* a flat ring (or a disc, r0 = 0) on the back half's floor, about the hub */
static void dvd_ring(float r0, float r1, float z, uint32_t rgb, uint32_t tint, const Mirror *mirror, float cx, float cy,
                     float scale)
{
    enum { SEG = 40 };
    const float hx = 0.0f, hy = case_floor + DVD_H * 0.5f, n[3] = {0, 0, 1};
    const float p0[3] = {hx, hy, z};
    if (!dvd_facing(p0, n, false, mirror))
        return;
    const uint32_t argb = tinted(tint, dvd_light(n, false), rgb);
    static PlatVertex tris[SEG * 6];
    int t = 0;
    for (int i = 0; i < SEG; ++i)
    {
        const float a = 6.2831853f * (float)i / SEG, b = 6.2831853f * (float)(i + 1) / SEG;
        const PlatVertex ia = case_vertex(hx + cosf(a) * r0, hy + sinf(a) * r0, z, 0, 0, argb, mirror, cx, cy, scale);
        const PlatVertex ib = case_vertex(hx + cosf(b) * r0, hy + sinf(b) * r0, z, 0, 0, argb, mirror, cx, cy, scale);
        const PlatVertex oa = case_vertex(hx + cosf(a) * r1, hy + sinf(a) * r1, z, 0, 0, argb, mirror, cx, cy, scale);
        const PlatVertex ob = case_vertex(hx + cosf(b) * r1, hy + sinf(b) * r1, z, 0, 0, argb, mirror, cx, cy, scale);
        tris[t++] = oa, tris[t++] = ob, tris[t++] = ib;
        if (r0 > 0.0f)
            tris[t++] = oa, tris[t++] = ib, tris[t++] = ia;
    }
    plat_draw_mesh(NULL, tris, t, NULL, 0);
}

/* The back half: its back, its walls, and with the front swung open, its inside (the floor, the rim, the hub) */
static void dvd_back_half(bool open, uint32_t tint, const Mirror *mirror, float cx, float cy, float scale)
{
    const float zb = -DVD_D * 0.5f, floor_z = zb + DVD_WALL;
    dvd_face(0.0f, zb, -1.0f, false, 0x17181cu, tint, mirror, cx, cy, scale);
    if (back_art && !mirror)
    {
        /* the game's box back (case3d_case_art) under the back's clear sleeve, almost to its edges; seen from behind,
         * its left is the case's right */
        const float w = DVD_W - 2.4f, h = DVD_H - 2.4f, n[3] = {0, 0, -1};
        const float o[3] = {w * 0.5f, case_floor + DVD_H - 1.2f, zb - 0.03f}, eu[3] = {-w, 0, 0}, ev[3] = {0, -h, 0};
        float uv[4];
        fill_uv(back_art, w, h, uv);
        dvd_picture(back_art, o, eu, ev, uv[0], uv[1], uv[2], uv[3], n, false, tinted(tint, dvd_light(n, false), 0xffffffu),
                    NULL, cx, cy, scale);
    }
    dvd_walls(zb, 0.0f, false, 0.0f, 0.5f, tint, mirror, cx, cy, scale); /* the front half's walls are its own */
    if (!open)
        return;
    /* the rim's top, round the inside */
    float o[DVD_OUTLINE][2], in[DVD_OUTLINE][2];
    dvd_outline(o, 0.0f);
    dvd_outline(in, DVD_WALL);
    const float up[3] = {0, 0, 1};
    for (int i = 0; i < DVD_OUTLINE; ++i)
    {
        const int j = (i + 1) % DVD_OUTLINE;
        const float q[4][3] = {{o[i][0], o[i][1], 0}, {o[j][0], o[j][1], 0}, {in[j][0], in[j][1], 0}, {in[i][0], in[i][1], 0}};
        dvd_poly(q, 4, up, false, 0x2a2b30u, tint, mirror, cx, cy, scale);
    }
    dvd_face(DVD_WALL, floor_z, 1.0f, false, 0x1e1f24u, tint, mirror, cx, cy, scale);
    if (cart)
    {
        /* a snap case: the cartridge's recess, a rim round a darker bed */
        const int k = cart_kind();
        const float hy = case_floor + DVD_H * 0.5f, n[3] = {0, 0, 1};
        for (int r = 0; r < 2; ++r)
        {
            /* (a cartridge lying on its side: its recess too) */
            const float across = cart_turned() ? CARTS[k].h : CARTS[k].w, along = cart_turned() ? CARTS[k].w : CARTS[k].h;
            const float hh = (along * 0.5f) * cart_lying_scale() + (r ? 0.4f : 1.6f),
                        hw = (across * 0.5f) * cart_lying_scale() + (r ? 0.4f : 1.6f);
            const float z = floor_z + 0.01f * (float)(r + 1);
            const float q[4][3] = {{-hw, hy - hh, z}, {hw, hy - hh, z}, {hw, hy + hh, z}, {-hw, hy + hh, z}};
            dvd_poly(q, 4, n, false, r ? 0x0f1013u : 0x2a2b31u, tint, mirror, cx, cy, scale);
        }
        return;
    }
    /* the CD's shallow bed round the hub, and the hub: its teeth round the hole */
    dvd_ring(DISC_R - 0.5f, DISC_R + 0.2f, floor_z + 0.01f, 0x2b2c32u, tint, mirror, cx, cy, scale);
    dvd_ring(0.0f, DVD_HUB_R + 2.4f, floor_z + 0.02f, 0x24252au, tint, mirror, cx, cy, scale);
    const float hy = case_floor + DVD_H * 0.5f, tooth_z = floor_z + 0.7f;
    for (int i = 0; i < 12; ++i)
    {
        const float a = 6.2831853f * (float)i / 12.0f, w = 0.17f;
        const float c0 = cosf(a - w), s0 = sinf(a - w), c1 = cosf(a + w), s1 = sinf(a + w);
        const float q[4][3] = {{c0 * 3.6f, hy + s0 * 3.6f, tooth_z}, {c0 * DVD_HUB_R, hy + s0 * DVD_HUB_R, tooth_z},
                               {c1 * DVD_HUB_R, hy + s1 * DVD_HUB_R, tooth_z}, {c1 * 3.6f, hy + s1 * 3.6f, tooth_z}};
        const float n[3] = {0, 0, 1};
        dvd_poly(q, 4, n, false, 0x3a3b42u, tint, mirror, cx, cy, scale);
    }
    dvd_ring(0.0f, 3.3f, tooth_z + 0.01f, 0x0e0e11u, tint, mirror, cx, cy, scale);
}

/* The front half: its walls, its front with the cover under the clear sleeve, and once it swings open, its inside
 * (with the clips that hold a booklet) */
static void dvd_front_half(PlatTexture *cover, uint32_t tint, float alpha, const Mirror *mirror, float cx, float cy,
                           float scale)
{
    const float zf = DVD_D * 0.5f;
    dvd_walls(0.0f, zf, true, 0.5f, 1.0f, tint, mirror, cx, cy, scale);
    dvd_face(0.0f, 0.0f, -1.0f, true, 0x1a1b1fu, tint, mirror, cx, cy, scale);
    for (int i = 0; i < 2; ++i) /* the booklet clips, near its outer edge, top and bottom */
    {
        const float y = i ? case_floor + DVD_H - 9.0f : case_floor + 6.0f, x = DVD_W * 0.5f - 7.0f;
        const float q[4][3] = {{x, y + 3.0f, -0.05f}, {x + 4.0f, y + 3.0f, -0.05f}, {x + 4.0f, y, -0.05f}, {x, y, -0.05f}};
        const float n[3] = {0, 0, -1};
        dvd_poly(q, 4, n, true, 0x2e2f35u, tint, mirror, cx, cy, scale);
    }
    dvd_face(0.0f, zf, 1.0f, true, 0x141518u, tint, mirror, cx, cy, scale);
    /* the cover, the whole picture stretched to the sleeve's window */
    const float n[3] = {0, 0, 1};
    const float o[3] = {-DVD_W * 0.5f + DVD_RIM, case_floor + DVD_H - DVD_RIM, zf + 0.01f};
    const float eu[3] = {DVD_W - 2.0f * DVD_RIM, 0, 0}, ev[3] = {0, -(DVD_H - 2.0f * DVD_RIM), 0};
    const float k = !lighting_on ? 1.0f : matte ? dvd_light(n, true) : 0.86f + 0.14f * dvd_light(n, true);
    dvd_picture(cover, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, n, true,
                cover ? tinted(tint, k, 0xffffffu) : tinted(tint, k, part_colors[PART_PROMO] & 0xffffffu), mirror, cx, cy,
                scale);
    /* the clear sleeve's shine */
    if (!mirror && lighting_on && !matte)
    {
        const float mid = case_floor + DVD_H * 0.5f;
        const Sheet sleeve = {{0, mid, zf + 0.02f}, {DVD_W * 0.5f, 0, 0}, {0, DVD_H * 0.5f, 0}, {0, 0, 1},
                              0.90f, 0.24f, 0.08f, 0.0f, true};
        draw_sheet(&sleeve, cx, cy, scale, alpha);
    }
}

static void draw_dvd_case(const Pt *pts, const Pt *mirrored, PlatTexture *cover, uint32_t tint, float cx, float cy,
                          float scale, bool reflection, bool disc_last, float c, float s)
{
    const float alpha = ((tint >> 24) & 0xff) / 255.0f;
    const bool open = launch_on && launch_open > 0.001f;
    const bool disc_out = launch_on && !launch_tray && launch_open > 0.01f;
    if (reflection)
    {
        const Mirror mirror = {DVD_H * 0.55f, 0.34f};
        dvd_back_half(open, tint, &mirror, cx, cy, scale);
        if (disc_out && !disc_last && !cart) /* a cartridge: none, as a HuCard */
        {
            draw_cd(mirrored, cover, tint, cx, cy, scale, &mirror, false);
        }
        dvd_front_half(cover, tint, alpha, &mirror, cx, cy, scale);
        if (floor_shadow_strength > 0.0f)
            draw_contact_shadow(c, s, cx, cy, scale, alpha * floor_shadow_strength);
    }
    if (c < 0.0f && !open)
    {
        /* turned round (case3d_turn_round): the back half nearest, drawn last */
        dvd_front_half(cover, tint, alpha, NULL, cx, cy, scale);
        dvd_back_half(open, tint, NULL, cx, cy, scale);
        return;
    }
    dvd_back_half(open, tint, NULL, cx, cy, scale);
    if (launch_on && !disc_last)
        draw_disc(pts, cover, tint, cx, cy, scale);
    dvd_front_half(cover, tint, alpha, NULL, cx, cy, scale);
    if (disc_last)
        draw_disc(pts, cover, tint, cx, cy, scale);
}

/* CycleStation: a Super Nintendo / Super Famicom game's cardboard box (case3d_box), a plain box with the cover printed on
 * its front and its edges carrying on from the cover's (a North American box is 184 x 133 x 38 mm; a Super Famicom one
 * as wide and lower: its height follows the cover's shape). Launched, the cartridge comes up out of its top and towards
 * the screen. In model units (0.444 a millimetre, as the DVD case). */
static float bx_h = BOX_H;   /* the box drawn: its height (by its cover) */
static float bx_w = BOX_W, bx_depth = BOX_DEPTH; /* its width, its depth over its height (StereoStation's kinds) */
static const struct
{
    float w, h;
    float label[4]; /* the label's frame on the picture: left, right, top, bottom (0..1, from the picture's top) */
    const char *file;
#if defined(STATION_VB)
} BOX_CARTS[2] = {{40.0f, 30.2f, {0.080f, 0.920f, 0.300f, 0.930f}, "case_cart_vb.png"},  /* about 90 x 68 mm */
                  {40.0f, 30.2f, {0.080f, 0.920f, 0.300f, 0.930f}, "case_cart_vb.png"}};
#define BOX_CART_GREY(k) ((void)(k), 0x2c2c31u) /* RedStation: a dark cartridge */
#define BOX_CART_OUTLINE(k) ((void)(k), 3)      /* its top corners rounded */
#elif defined(STATION_STEREO)
} BOX_CARTS[2] = {{53.3f, 59.1f, {0.400f, 0.940f, 0.040f, 0.720f}, "case_cart_nes.png"},  /* 120 x 133 mm */
                  {48.0f, 30.2f, {0.070f, 0.930f, 0.080f, 0.800f}, "case_cart_fc.png"}}; /* 108 x 68 mm */
#define BOX_CART_GREY(k) ((k) ? 0x2f2f33u : 0x8e8e92u) /* the NES's grey; a Famicom one dark */
#define BOX_CART_OUTLINE(k) ((void)(k), 4)            /* square, its corners a little rounded */
#else
} BOX_CARTS[2] = {{53.3f, 41.6f, {0.090f, 0.910f, 0.360f, 0.930f}, "case_cart_snes.png"},
                  {57.8f, 39.1f, {0.100f, 0.900f, 0.300f, 0.920f}, "case_cart_sfc.png"}};
#define BOX_CART_GREY(k) ((k) ? 0x9c9ca2u : 0x86868cu)
#define BOX_CART_OUTLINE(k) ((k) ? 3 : 2) /* the North American one's stepped shoulders, the Super Famicom's round top */
#endif
static PlatTexture *box_cart_tex[2];
static int box_cart_state[2];

static void box_faces(PlatTexture *cover, uint32_t tint, const Mirror *mirror, float cx, float cy, float scale)
{
    const float w = bx_w, h = bx_h, d = bx_h * bx_depth, x0 = -w * 0.5f, x1 = w * 0.5f, y0 = case_floor,
                y1 = case_floor + h, z0 = -d * 0.5f, z1 = d * 0.5f;
#define BOX_LIT(n) (cover ? tinted(tint, !lighting_on ? 1.0f : matte ? dvd_light(n, false) : 0.80f + 0.20f * dvd_light(n, false), 0xffffffu) \
                          : tinted(tint, dvd_light(n, false), part_colors[PART_PROMO] & 0xffffffu))
    /* the back and the bottom: plain card */
    {
        const float n[3] = {0, 0, -1};
        const float q[4][3] = {{x1, y1, z0}, {x0, y1, z0}, {x0, y0, z0}, {x1, y0, z0}};
        dvd_poly(q, 4, n, false, 0x2b2b30u, tint, mirror, cx, cy, scale);
        if (back_art && !mirror)
        {
            /* the game's box back (case3d_case_art), the whole back; seen from behind, its left is the box's right */
            const float o[3] = {x1, y1, z0 - 0.03f}, eu[3] = {-w, 0, 0}, ev[3] = {0, -h, 0};
            float uv[4];
            fill_uv(back_art, w, h, uv);
            dvd_picture(back_art, o, eu, ev, uv[0], uv[1], uv[2], uv[3], n, false, BOX_LIT(n), NULL, cx, cy, scale);
        }
        const float nb[3] = {0, -1, 0};
        const float b[4][3] = {{x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0}, {x0, y0, z0}};
        dvd_poly(b, 4, nb, false, 0x1d1d21u, tint, mirror, cx, cy, scale);
    }
    /* the sides and the top: plain black card */
    {
        const float nl[3] = {-1, 0, 0}, l[4][3] = {{x0, y1, z0}, {x0, y1, z1}, {x0, y0, z1}, {x0, y0, z0}};
        dvd_poly(l, 4, nl, false, 0x141416u, tint, mirror, cx, cy, scale);
        if (spine_art && !mirror)
        {
            /* the game's own box side (case3d_case_art) down its left; seen from the left, its left is the box's back */
            const float o[3] = {x0 - 0.03f, y1, z0}, eu[3] = {0, 0, z1 - z0}, ev[3] = {0, -h, 0};
            dvd_picture(spine_art, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, nl, false, BOX_LIT(nl), NULL, cx, cy, scale);
        }
        const float nr[3] = {1, 0, 0}, r[4][3] = {{x1, y1, z1}, {x1, y1, z0}, {x1, y0, z0}, {x1, y0, z1}};
        dvd_poly(r, 4, nr, false, 0x141416u, tint, mirror, cx, cy, scale);
        const float nt[3] = {0, 1, 0}, t[4][3] = {{x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}};
        dvd_poly(t, 4, nt, false, 0x1a1a1du, tint, mirror, cx, cy, scale);
        if (top_art && !mirror)
        {
            /* the game's own box top (case3d_top_art): read from the front, its top edge at the back */
            const float o[3] = {x0, y1 + 0.03f, z0}, eu[3] = {w, 0, 0}, ev[3] = {0, 0, z1 - z0};
            dvd_picture(top_art, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, nt, false, BOX_LIT(nt), NULL, cx, cy, scale);
        }
    }
    /* the front: the cover */
    {
        const float n[3] = {0, 0, 1}, o[3] = {x0, y1, z1}, eu[3] = {w, 0, 0}, ev[3] = {0, -h, 0};
        /* the picture of a game without a cover, whole and in its shape: as high as the front, its edges (its plain
         * background) drawn out to the sides */
        float u0 = 0.0f, u1 = 1.0f, v0 = 0.0f, v1 = 1.0f;
        int tw = 0, th = 0;
        if (matte && cover)
            plat_texture_size(cover, &tw, &th);
        if (tw > 0 && th > 0)
        {
            const float span = (w / h) / ((float)tw / (float)th);
            if (span >= 1.0f)
                u0 = 0.5f - 0.5f * span, u1 = 0.5f + 0.5f * span;
            else
                v0 = 0.5f - 0.5f / span, v1 = 0.5f + 0.5f / span;
        }
        dvd_picture(cover, o, eu, ev, u0, v0, u1, v1, n, false, BOX_LIT(n), mirror, cx, cy, scale);
    }
#undef BOX_LIT
}

/* the cartridge coming out: its middle at (mx, my, mz) in the box's units, `grow` times its size */
static void box_cartridge(PlatTexture *cover, uint32_t tint, float mx, float my, float mz, float grow, float cx,
                          float cy, float scale)
{
    if (disc_hidden)
        return;
    const int k = box == 2 ? 1 : 0;
    if (!box_cart_state[k])
    {
        box_cart_state[k] = -1;
        char path[512];
        plat_asset_path(path, sizeof(path), BOX_CARTS[k].file);
        int w = 0, h = 0, comp = 0;
        unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
        if (rgba)
        {
            box_cart_tex[k] = plat_texture_create_mips(rgba, w, h);
            stbi_image_free(rgba);
            box_cart_state[k] = box_cart_tex[k] ? 1 : -1;
        }
        SwanStationPS5_log("case3d: %s %s", BOX_CARTS[k].file, box_cart_state[k] > 0 ? "ready" : "missing");
    }
    const float w = BOX_CARTS[k].w * grow, h = BOX_CARTS[k].h * grow, t = 8.0f * grow;
    const float x0 = mx - w * 0.5f, x1 = mx + w * 0.5f, y0 = my - h * 0.5f, y1 = my + h * 0.5f, zb = mz - t * 0.5f,
                zt = mz + t * 0.5f;
    if (disc_art)
    {
        /* the cartridge's own picture (its scan, its background clear), flat, in its shape */
        float hw, hh;
        fit_in(disc_art, w, h, &hw, &hh);
        const float pup[3] = {0, 0, 1};
        const float o[3] = {mx - hw, my + hh, zt}, eu[3] = {hw * 2.0f, 0, 0}, ev[3] = {0, -hh * 2.0f, 0};
        dvd_picture(disc_art, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, pup, false, tinted(tint, dvd_light(pup, false), 0xffffffu),
                    NULL, cx, cy, scale);
        return;
    }
    const uint32_t grey = BOX_CART_GREY(k);
    /* its sides round its outline */
    cart_sides(BOX_CART_OUTLINE(k), h / w, x0, y1, w, h, zb, zt, grey, true, tint, cx, cy, scale);
    const float up[3] = {0, 0, 1};
    const uint32_t argb = tinted(tint, dvd_light(up, false), 0xffffffu);
    {
        const float o[3] = {x0, y1, zt}, eu[3] = {w, 0, 0}, ev[3] = {0, -h, 0};
        if (box_cart_state[k] > 0)
            dvd_picture(box_cart_tex[k], o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, up, false, argb, NULL, cx, cy, scale);
        else
        {
            const float q[4][3] = {{x0, y1, zt}, {x0, y0, zt}, {x1, y0, zt}, {x1, y1, zt}};
            dvd_poly(q, 4, up, false, grey, tint, NULL, cx, cy, scale);
        }
    }
    if (!cover)
        return;
    /* the label: the cover, its middle as wide as the label allows */
    const float *L = BOX_CARTS[k].label;
    const float lx0 = x0 + w * L[0], lx1 = x0 + w * L[1], ly1 = y1 - h * L[2], ly0 = y1 - h * L[3];
    int tw = 1, th = 1;
    plat_texture_size(cover, &tw, &th);
    const float lw = lx1 - lx0, lh = ly1 - ly0, fit = fmaxf(lw / (float)tw, lh / (float)th);
    const float cu = lw / ((float)tw * fit), cv = lh / ((float)th * fit);
    const float o[3] = {lx0, ly1, zt + 0.03f}, eu[3] = {lw, 0, 0}, ev[3] = {0, -lh, 0};
    dvd_picture(cover, o, eu, ev, 0.5f - 0.5f * cu, 0.5f - 0.5f * cv, 0.5f + 0.5f * cu, 0.5f + 0.5f * cv, up, false, argb,
                NULL, cx, cy, scale);
}


#if defined(STATION_STEREO)
/* StereoStation: a Famicom Disk System game's case (case3d_box 3): clear plastic, the game's cover behind its front, which
 * flips down from its bottom edge (opened in Details, or launched) to the yellow disk standing inside; launched, the disk
 * comes out towards the screen. The disk: its scan (Skraper's "support"), else assets/case_fds_disk.png (generic, its
 * label the cover). */
static PlatTexture *fds_disk_tex;
static int fds_disk_state;
static float fds_dw = 43.4f, fds_dh = 51.4f; /* the disk in the case drawn: as large as it holds (draw_view) */

/* the case's clear plastic: the tint's colour, mostly see-through */
static uint32_t fds_clear(uint32_t tint)
{
    return (tint & 0x00ffffffu) | (uint32_t)(((tint >> 24) & 0xff) * FDS_CLEAR / 255) << 24;
}

static void fds_disk(PlatTexture *cover, uint32_t tint, float mx, float my, float mz, float grow, float cx, float cy,
                     float scale)
{
    if (disc_hidden)
        return;
    const float up[3] = {0, 0, 1};
    const uint32_t argb = tinted(tint, dvd_light(up, false), 0xffffffu);
    const float w = fds_dw * grow, h = fds_dh * grow;
    if (disc_art)
    {
        /* the disk's scan, as wide as the disk, its bottom edge (the band) at the disk's bottom, however its shape; a
         * little wider again (FDS_SCAN_MARGIN), for the clear border a scan has round it */
        int tw = 1, th = 1;
        plat_texture_size(disc_art, &tw, &th);
        const float sw = w * (1.0f + 2.0f * FDS_SCAN_MARGIN), sh = sw * (float)th / (float)(tw > 0 ? tw : 1);
        const float o[3] = {mx - sw * 0.5f, my - h * 0.5f + sh - sw * FDS_SCAN_MARGIN, mz}, eu[3] = {sw, 0, 0},
                    ev[3] = {0, -sh, 0};
        dvd_picture(disc_art, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, up, false, argb, NULL, cx, cy, scale);
        return;
    }
    if (!fds_disk_state)
    {
        fds_disk_state = -1;
        char path[512];
        plat_asset_path(path, sizeof(path), "case_fds_disk.png");
        int tw = 0, th = 0, comp = 0;
        unsigned char *rgba = stbi_load(path, &tw, &th, &comp, 4);
        if (rgba)
        {
            fds_disk_tex = plat_texture_create_mips(rgba, tw, th);
            stbi_image_free(rgba);
            fds_disk_state = fds_disk_tex ? 1 : -1;
        }
    }
    const float o[3] = {mx - w * 0.5f, my + h * 0.5f, mz}, eu[3] = {w, 0, 0}, ev[3] = {0, -h, 0};
    if (fds_disk_state > 0)
        dvd_picture(fds_disk_tex, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, up, false, argb, NULL, cx, cy, scale);
    else
    {
        const float q[4][3] = {{o[0], o[1], mz}, {o[0], o[1] - h, mz}, {o[0] + w, o[1] - h, mz}, {o[0] + w, o[1], mz}};
        dvd_poly(q, 4, up, false, 0xe8b82au, tint, NULL, cx, cy, scale);
    }
    if (!cover)
        return;
    /* its label: the cover, across the disk's lower part (as the real ones' stickers are) */
    const float lx0 = o[0] + w * 0.08f, lx1 = o[0] + w * 0.92f, ly1 = o[1] - h * 0.58f, ly0 = o[1] - h * 0.86f;
    float uv[4];
    fill_uv(cover, lx1 - lx0, ly1 - ly0, uv);
    const float lo[3] = {lx0, ly1, mz + 0.03f}, leu[3] = {lx1 - lx0, 0, 0}, lev[3] = {0, ly0 - ly1, 0};
    dvd_picture(cover, lo, leu, lev, uv[0], uv[1], uv[2], uv[3], up, false, argb, NULL, cx, cy, scale);
}

/* the case: its back half (clear plastic round a light back), the disk, then its front, flipped down by `open` */
static void fds_faces(PlatTexture *cover, uint32_t tint, const Mirror *mirror, float open, float cx, float cy,
                      float scale)
{
    (void)cover;
    const float w = bx_w, h = bx_h, d = bx_h * bx_depth, x0 = -w * 0.5f, x1 = w * 0.5f, y0 = case_floor,
                y1 = case_floor + h, z0 = -d * 0.5f, z1 = d * 0.5f;
    const uint32_t clear = 0xe8ecf0u, edge = 0xdfe4eau, inside = 0xd0d6dcu;
    const uint32_t glass = fds_clear(tint); /* the plastic, see-through */
    {
        const float n[3] = {0, 0, -1}, q[4][3] = {{x1, y1, z0}, {x0, y1, z0}, {x0, y0, z0}, {x1, y0, z0}};
        dvd_poly(q, 4, n, false, clear, glass, mirror, cx, cy, scale);
        if (back_art && !mirror)
        {
            /* the game's own back, over the whole back: a Disk System back is scanned lying down and upside down, so
             * turned a quarter (its top to the left, as the case is seen from behind), and scaled to fill it */
            const float hw = w * 0.5f, hh = h * 0.5f, ym = y0 + h * 0.5f;
            /* (the picture's u down the back, its v across it towards the case's left: seen from behind, the right) */
            const float o[3] = {-hw, ym + hh, z0 - 0.03f}, eu[3] = {0, -hh * 2.0f, 0}, ev[3] = {hw * 2.0f, 0, 0};
            dvd_picture(back_art, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, n, false,
                        tinted(tint, dvd_light(n, false), 0xffffffu), NULL, cx, cy, scale);
        }
        /* inside: the back wall, seen once the front is down */
        const float ni[3] = {0, 0, 1}, qi[4][3] = {{x0, y1, z0 + 0.4f}, {x0, y0, z0 + 0.4f}, {x1, y0, z0 + 0.4f}, {x1, y1, z0 + 0.4f}};
        if (open > 0.001f)
            dvd_poly(qi, 4, ni, false, inside, glass, mirror, cx, cy, scale);
    }
    const float nb[3] = {0, -1, 0}, b[4][3] = {{x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0}, {x0, y0, z0}};
    dvd_poly(b, 4, nb, false, edge, glass, mirror, cx, cy, scale);
    /* its sides: solid white plastic; its top and bottom clear */
    const float nl[3] = {-1, 0, 0}, l[4][3] = {{x0, y1, z0}, {x0, y1, z1}, {x0, y0, z1}, {x0, y0, z0}};
    dvd_poly(l, 4, nl, false, 0xf4f4f1u, tint, mirror, cx, cy, scale);
    if (spine_art && !mirror)
    {
        /* the game's own side strip (scanned lying down, upside down): along the side, read from the top down */
        const float o[3] = {x0 - 0.03f, y0, z1}, eu[3] = {0, h, 0}, ev[3] = {0, 0, z0 - z1};
        dvd_picture(spine_art, o, eu, ev, 0.0f, 0.0f, 1.0f, 1.0f, nl, false, tinted(tint, dvd_light(nl, false), 0xffffffu),
                    NULL, cx, cy, scale);
    }
    const float nr[3] = {1, 0, 0}, r[4][3] = {{x1, y1, z1}, {x1, y1, z0}, {x1, y0, z0}, {x1, y0, z1}};
    dvd_poly(r, 4, nr, false, 0xf4f4f1u, tint, mirror, cx, cy, scale);
    const float nt[3] = {0, 1, 0}, t[4][3] = {{x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}};
    dvd_poly(t, 4, nt, false, edge, glass, mirror, cx, cy, scale);
}

/* the front: the cover behind clear plastic, on a hinge along the bottom front edge, `a` radians down */
static void fds_lid(PlatTexture *cover, uint32_t tint, const Mirror *mirror, float a, float cx, float cy, float scale)
{
    const float w = bx_w, h = bx_h, d = bx_h * bx_depth, x0 = -w * 0.5f, y0 = case_floor, z1 = d * 0.5f;
    const float ca = cosf(a), sa = sinf(a);
    const float o[3] = {x0, y0 + h * ca, z1 + h * sa}, ev[3] = {0, -h * ca, -h * sa};
    const float n[3] = {0, -sa, ca}, back[3] = {0, sa, -ca};
    /* its inside, clear plastic, once it's open */
    {
        const float q[4][3] = {{o[0] + w, o[1], o[2]}, {o[0] + w, y0, z1}, {o[0], y0, z1}, {o[0], o[1], o[2]}};
        dvd_poly(q, 4, back, false, 0xd8dde3u, fds_clear(tint), mirror, cx, cy, scale);
    }
    /* the front: clear plastic, faint (the disk seen through it in its own yellow), the cover over it whole (the case
     * is its shape): its blank bottom strip made clear as it loaded (src/covers.c, fds_clear_bottom), the disk's band
     * showing there */
    const float q[4][3] = {{o[0], o[1], o[2]}, {o[0], y0, z1}, {o[0] + w, y0, z1}, {o[0] + w, o[1], o[2]}};
    dvd_poly(q, 4, n, false, 0xeef2f6u, (tint & 0x00ffffffu) | (((tint >> 24) & 0xffu) * 0x20u / 255u) << 24, mirror, cx, cy,
             scale);
    if (!cover)
    {
        dvd_poly(q, 4, n, false, part_colors[PART_PROMO] & 0xffffffu, tint, mirror, cx, cy, scale);
        return;
    }
    /* the insert: the cover, whole (its blank bottom strip cut off as it loaded: src/covers.c, fds_crop_bottom), down
     * to the top of the disk's band (FDS_BAND of it, its embossed lettering), the band in the clear strip below it */
    const float keep = 1.0f - (FDS_DISK_FLOOR + fds_dh * FDS_BAND) / h;
    const float po[3] = {o[0] + n[0] * 0.03f, o[1] + n[1] * 0.03f, o[2] + n[2] * 0.03f}, peu[3] = {w, 0, 0},
                pev[3] = {ev[0] * keep, ev[1] * keep, ev[2] * keep};
    dvd_picture(cover, po, peu, pev, 0.0f, 0.0f, 1.0f, 1.0f, n, false,
                tinted(tint, !lighting_on ? 1.0f : 0.80f + 0.20f * dvd_light(n, false), 0xffffffu), mirror, cx, cy,
                scale);
}

static void draw_fds(PlatTexture *cover, uint32_t tint, float cx, float cy, float scale, bool reflection, float c, float s)
{
    const float alpha = ((tint >> 24) & 0xff) / 255.0f;
    /* opened (Details) or launched: the front flips down, then (launched) the disk comes out towards the screen */
    float open = 0.0f, fwd = 0.0f;
    if (launch_on)
    {
        open = fminf(launch_open / 0.6f, 1.0f);
        open = open * open * (3.0f - 2.0f * open);
        if (!launch_tray)
            fwd = fminf(launch_spin / 18.0f, 1.0f), fwd = fwd * fwd * (3.0f - 2.0f * fwd);
    }
    if (reflection)
    {
        const Mirror mirror = {bx_h * 0.55f, 0.34f};
        fds_faces(cover, tint, &mirror, 0.0f, cx, cy, scale);
        fds_lid(cover, tint, &mirror, 0.0f, cx, cy, scale);
        if (floor_shadow_strength > 0.0f)
            draw_contact_shadow(c, s, cx, cy, scale, alpha * floor_shadow_strength);
    }
    /* opened, the disk comes out of the case, larger (FDS_OPEN_GROW), in front of its middle; launched,
     * it comes on towards the screen */
    float out = fminf(fmaxf((open - 0.6f) / 0.4f, 0.0f), 1.0f); /* (once the front is mostly down) */
    out = out * out * (3.0f - 2.0f * out);
    const float d = bx_h * bx_depth;
    const float dz = -d * 0.5f + 1.2f + out * (d + 3.0f) + fwd * 18.0f;
    /* out of the case: FDS_OPEN_GROW larger, but all of it on the screen (Details grows the case too), and its middle at
     * the middle of the screen's height, the case's turn and tilt and the perspective allowed for */
    const float screen_h = (float)plat_height(), near = VIEW_DISTANCE / (VIEW_DISTANCE - dz);
    const float fit = 0.9f * screen_h / (fds_dh * scale * near);
    const float big = fmaxf(1.0f, fminf(FDS_OPEN_GROW, fit));
    const float grow = (1.0f + (big - 1.0f) * out) * (1.0f + 0.25f * fwd);
    const float in_y = case_floor + FDS_DISK_FLOOR + fds_dh * 0.5f;
    float out_y = (cy - screen_h * 0.5f) / (scale * near);
    for (int i = 0; i < 3; ++i)
    {
        float px, py, pz;
        turn_point(0.0f, out_y, dz, &px, &py, &pz);
        const float persp = VIEW_DISTANCE / (VIEW_DISTANCE - pz), sy = cy - py * scale * persp;
        out_y += (sy - screen_h * 0.5f) / (scale * persp);
    }
    const float my = in_y + (out_y - in_y) * out;
    fds_faces(cover, tint, NULL, open, cx, cy, scale);
    if (out <= 0.0f)
        fds_disk(cover, tint, 0.0f, my, dz, grow, cx, cy, scale); /* (closed, its band shows below the insert) */
    fds_lid(cover, tint, NULL, open * FDS_LID_OPEN, cx, cy, scale);
    if (out > 0.0f)
        fds_disk(cover, tint, 0.0f, my, dz, grow, cx, cy, scale); /* out of the case, in front of the front lying down */
}
#endif

#define CART_FRONT 1.45f       /* CycleStation: the cartridge in front of its opened box, this much over its own size */
/* the cartridge in front of its box: CART_FRONT over its size, but no taller than CART_FRONT_MAX of the box (an NES
 * cartridge, nearly as tall as its box, stays its own size) */
#define CART_FRONT_MAX 0.80f
static float cart_front(float cart_h)
{
#if defined(STATION_STEREO)
    return fminf(CART_FRONT, fmaxf(1.0f, CART_FRONT_MAX * bx_h / cart_h));
#else
    (void)cart_h;
    return CART_FRONT;
#endif
}

#define CART_LAUNCH_GROW 0.08f /* and a launch makes it only a little larger again (a whole box's height already) */

static void draw_box(PlatTexture *cover, uint32_t tint, float cx, float cy, float scale, bool reflection, float c,
                     float s)
{
#if defined(STATION_STEREO)
    if (box == 3)
    {
        draw_fds(cover, tint, cx, cy, scale, reflection, c, s);
        return;
    }
#endif
    const float alpha = ((tint >> 24) & 0xff) / 255.0f;
    if (reflection)
    {
        const Mirror mirror = {bx_h * 0.55f, 0.34f};
        box_faces(cover, tint, &mirror, cx, cy, scale);
        if (floor_shadow_strength > 0.0f)
            draw_contact_shadow(c, s, cx, cy, scale, alpha * floor_shadow_strength);
    }
    /* opened (Details) or launched: the cartridge rises out of the top (behind the box's front while it's still in),
     * then comes down in front of the box, larger (CART_FRONT), all of it in sight; a launch then brings it a little
     * nearer (CART_LAUNCH_GROW) */
    float rise = 0.0f, fwd = 0.0f, near_t = 0.0f;
    if (launch_on)
    {
        rise = fminf(launch_open / 0.45f, 1.0f);
        fwd = fminf(fmaxf((launch_open - 0.45f) / 0.55f, 0.0f), 1.0f);
        fwd = fwd * fwd * (3.0f - 2.0f * fwd);
        if (!launch_tray)
            near_t = fminf(launch_spin / 18.0f, 1.0f);
    }
    const int k = box == 2 ? 1 : 0;
    const float ch = BOX_CARTS[k].h, start_y = case_floor + bx_h - ch * 0.5f - 2.0f,
                end_y = case_floor + bx_h + ch * 0.5f + 3.0f, front_y = case_floor + bx_h * 0.5f;
    float my = start_y + (end_y - start_y) * rise * rise * (3.0f - 2.0f * rise);
    my += (front_y - my) * fwd;
    const float mz = fwd * (bx_h * bx_depth * 0.5f + 14.0f) + near_t * 10.0f,
                grow = (1.0f + (cart_front(ch) - 1.0f) * fwd) * (1.0f + CART_LAUNCH_GROW * near_t);
    const bool out = rise > 0.001f;
    const bool in_front = fwd > 0.0f;
    if (out && !in_front)
        box_cartridge(cover, tint, 0.0f, my, mz, grow, cx, cy, scale);
    box_faces(cover, tint, NULL, cx, cy, scale);
    if (out && in_front)
        box_cartridge(cover, tint, 0.0f, my, mz, grow, cx, cy, scale);
    (void)alpha; /* printed card: no glare */
}

void case3d_lighting(bool on)
{
    lighting_on = on;
}

void case3d_floor_shadow(float strength)
{
    floor_shadow_strength = strength < 0.0f ? 0.0f : strength > 1.0f ? 1.0f : strength;
}

void case3d_matte(bool on)
{
    matte_next = on;
}

void case3d_disc_art(PlatTexture *scan)
{
    disc_art_next = scan;
}

void case3d_top_art(PlatTexture *top)
{
    top_art_next = top;
}

void case3d_disc_art_pending(bool pending)
{
    disc_wait_next = pending;
}

void case3d_turn_round(void)
{
    back_next = true;
}

void case3d_case_art(PlatTexture *back, PlatTexture *spine)
{
    back_art_next = back;
    spine_art_next = spine;
}

void case3d_hucard(bool on)
{
    hucard_next = on;
}

void case3d_box(int kind)
{
#if defined(STATION_STEREO)
    box_next = kind >= 1 && kind <= 3 ? kind : 0; /* (3: a Disk System game's case) */
#else
    box_next = kind == 1 || kind == 2 ? kind : 0;
#endif
}

void case3d_boxes(bool on)
{
    boxes_shelf = on;
}

float case3d_box_base(void)
{
    return case3d_available() ? case_h / BOX_H : 1.0f;
}

float case3d_box_fit(void)
{
#if defined(STATION_STEREO)
    /* StereoStation: its boxes and Disk System cases beside the Master System's snap cases, all at their real sizes */
    return 1.0f;
#endif
    return case3d_available() ? case_w / BOX_W : 1.0f;
}

void case3d_cartridge(int kind)
{
    cart_next = kind >= 1 && kind <= 3 ? kind : 0; /* (3: StereoStation's Master System cartridge) */
}

void case3d_skip(void)
{
    launch_on = launch_tray = false;
    launch_open = launch_spin = 0.0f;
    disc_art_next = NULL;
    disc_wait_next = false;
    back_next = false;
    top_art_next = NULL;
}

void case3d_launch(float open, float spin, bool in_tray)
{
    launch_on = true;
    launch_tray = in_tray;
    launch_open = open < 0.0f ? 0.0f : open > 1.0f ? 1.0f : open;
    launch_spin = spin;
}

static void draw_view(PlatTexture *cover, float cx, float cy, float h, float yaw, float pitch, uint32_t tint,
                      bool reflection)
{
    if (!case3d_available() || ((tint >> 24) & 0xff) == 0)
        return;
    /* whatever turns the case (the stick, a knock, the shelf), its back never shows: it shows from 90 degrees on, so it
     * stops at case3d_max_yaw (80), at any tilt */
    const bool back_view = back_next; /* case3d_turn_round: the case may turn on round to its back */
    back_next = false;
    back_art = back_art_next; /* case3d_case_art: the game's own back and spine, for this case only */
    spine_art = spine_art_next;
    back_art_next = spine_art_next = NULL;
    top_art = top_art_next;
    top_art_next = NULL;
    if (!back_view)
        yaw = fmaxf(fminf(yaw, case3d_max_yaw()), -case3d_max_yaw());
    pitch = fmaxf(fminf(pitch, case3d_max_pitch()), -case3d_max_pitch());
    /* a tall case: as wide as a square one, its parts stretched up from the same table line, its CD moved up to its
     * middle */
    draw_style = style_of(cover);
    case_stretch = case3d_stretch(cover);
    cart = cart_next;
    cart_next = 0;
    box = box_next;
    box_next = 0;
    if (box)
    {
        /* CycleStation: the cardboard box, as high as its cover's shape makes it (a North American box's to a Super
         * Famicom one's, lower) */
        int tw = 0, th = 0;
        if (cover)
            plat_texture_size(cover, &tw, &th);
        /* a game without a cover (its picture matte): a North American box's, not the square picture's */
        const float ratio = tw > 0 && th > 0 && !matte_next ? (float)tw / (float)th : BOX_W / BOX_H;
        bx_w = BOX_W, bx_depth = BOX_DEPTH;
        bx_h = BOX_W / fminf(fmaxf(ratio, BOX_RATIO_MIN), BOX_RATIO_MAX);
#if defined(STATION_STEREO)
        if (box == 3)
        {
            /* the Disk System's case, as the real ones: the insert (the cover, as high as its shape makes it) over the
             * disk, as wide as the case holds, and its band below the insert, the case's height the two together */
            bx_w = FDS_CASE_W;
            float insert = FDS_CASE_W / fminf(fmaxf(ratio, 0.62f), 1.25f);
            fds_dw = bx_w - 0.4f, fds_dh = fds_dw / FDS_DISK_RATIO;
            /* the disk's top hidden behind the insert: a low one (a wide cover) a little taller, its cover stretched
             * up to 12%; lower still, a smaller disk */
            const float need = fds_dh * (1.0f - FDS_BAND) + FDS_DISK_FLOOR + 0.6f;
            if (need > insert)
                insert = fminf(need, insert * 1.12f);
            if (fds_dh * (1.0f - FDS_BAND) + FDS_DISK_FLOOR + 0.6f > insert)
                fds_dh = (insert - FDS_DISK_FLOOR - 0.6f) / (1.0f - FDS_BAND), fds_dw = fds_dh * FDS_DISK_RATIO;
            bx_h = insert + FDS_DISK_FLOOR + fds_dh * FDS_BAND;
            bx_depth = FDS_CASE_DEPTH * FDS_CASE_H / bx_h;
        }
#endif
        view_distance = VIEW_DISTANCE_BASE * 1.25f;
        matte = matte_next;
        matte_next = false;
        hucard_next = false;
        disc_art = disc_art_next; /* the cartridge's own picture, if it has one */
        disc_art_next = NULL;
        turn_c = cosf(yaw);
        turn_s = sinf(yaw);
        tilt_c = cosf(pitch);
        tilt_s = sinf(pitch);
        draw_style = 1; /* (for the contact shadow's size) */
        box_w = bx_w, box_h = bx_h, box_d = bx_h * bx_depth;
        case_thick = box_d / case_d; /* the contact shadow's depth */
        spine_extra = 0.0f;
        const float scale = h / case_h;
        draw_cx = cx;
        draw_scale = scale;
        draw_box(cover, tint, cx, cy, scale, reflection, turn_c, turn_s);
        launch_on = false;
        launch_open = launch_spin = 0.0f;
        view_distance = VIEW_DISTANCE_BASE;
        return;
    }
    if (cart)
    {
        /* MegaStation: a cartridge's snap case, built as the DVD case is, whatever the cover's shape */
        draw_style = 1;
        box_w = SNAP_CASE_W, box_h = SNAP_CASE_H, box_d = SNAP_CASE_D, box_corner = SNAP_CASE_CORNER;
        case_stretch = SNAP_CASE_H / case_h;
    }
    else
        box_w = DVD_CASE_W, box_h = DVD_CASE_H, box_d = DVD_CASE_D, box_corner = DVD_CASE_CORNER;
    disc_dy = (case_stretch - 1.0f) * -case_floor;
    case_thick = cart ? SNAP_CASE_D / case_d : case3d_thickness(case_stretch);
    spine_extra = case_stretch > 1.0f && draw_style == 0 ? SATURN_SPINE_EXTRA : 0.0f;
    disc_dz = (case_thick - 1.0f) * DISC_BED_Z;
    disc_dx = 0.0f;
    hinge_x = -case_w * 0.5f - spine_extra;
    hinge_z = HINGE_Z * case_thick;
    if (draw_style == 1)
    {
        /* the DVD case: the CD on the back half's hub, in its middle; the front half swings on the spine */
        disc_dx = -DISC_CX;
        disc_dy = case_floor + DVD_H * 0.5f - DISC_CY;
        disc_dz = -DVD_D * 0.5f + DVD_WALL + 0.05f - DISC_BED_Z;
        hinge_x = -DVD_W * 0.5f;
        hinge_z = 0.0f;
    }
    const float scale = h / case_h, c = cosf(yaw), s = sinf(yaw);
    /* the case must not come nearer as it opens (its lid swings towards the viewer): its perspective flattens out as it
     * opens */
    view_distance = VIEW_DISTANCE_BASE * (1.0f + 9.0f * launch_open);
    lid_c = cosf(launch_open * LID_OPEN);
    lid_s = sinf(launch_open * LID_OPEN);
    const float disc_t = launch_on && !launch_tray ? 0.4f * launch_open + 0.6f * fminf(launch_spin / 18.0f, 1.0f) : 0.0f;
    disc_lift = disc_t * 36.0f;
    hucard = hucard_next;
    hucard_next = false;
    disc_art = disc_art_next;
    disc_art_next = NULL;
    disc_hidden = disc_wait_next && !disc_art;
    disc_wait_next = false;
    /* a CD starts a little larger than the tray's own (DISC_REST) and ends as large as before */
    disc_scale = hucard || cart ? 1.0f + HUCARD_GROW * disc_t : DISC_REST + (1.0f + DISC_GROW - DISC_REST) * disc_t;
    if (hucard && disc_art) /* the HuCard's own scan larger; the drawn card at its size beside the case's */
        disc_scale *= HUCARD_BIG;
    disc_c = hucard || cart ? 1.0f : cosf(launch_spin); /* a HuCard or a cartridge doesn't spin */
    disc_s = hucard || cart ? 0.0f : -sinf(launch_spin);
    if (cart)
    {
        /* MegaStation: the cartridge lies on its side in its case (turned a quarter to the left, small enough to fit),
         * and stands up as it comes towards the screen */
        const float r = launch_tray ? 0.0f : fminf(launch_spin / 18.0f, 1.0f), up = r * r * (3.0f - 2.0f * r);
        const float a = cart_turned() ? 1.5707963f * (1.0f - up) : 0.0f;
        disc_c = cosf(a);
        disc_s = sinf(a);
        disc_scale *= cart_lying_scale() + (1.0f - cart_lying_scale()) * up;
    }
    /* past 90 degrees the lid lies out to the left of the hinge: the pair (case and lid) is kept centred where the case was
    cx += 0.5f * case_w * scale * fmaxf(-lid_c, 0.0f); */
    draw_cx = cx;
    draw_scale = scale;
    matte = matte_next;
    matte_next = false;
    turn_c = c;
    turn_s = s;
    tilt_c = cosf(pitch);
    tilt_s = sinf(pitch);
    static Pt *pts, *mirrored;
    static int pts_cap;
    if (pts_cap < vert_count)
    {
        Pt *grown = realloc(pts, (size_t)vert_count * sizeof(Pt));
        if (!grown)
            return;
        pts = grown;
        grown = realloc(mirrored, (size_t)vert_count * sizeof(Pt));
        if (!grown)
            return;
        mirrored = grown;
        pts_cap = vert_count;
    }
    for (int i = 0; i < vert_count; ++i)
    {
        const float *p = verts[i];
        Pt *o = &pts[i];
        float mx = p[0], my = p[1], mz = p[2];
        /* a tall case: wider at its left, for the Saturn case's grey strip down its front */
        if (vpart[i] < CASE_PARTS && p[0] < SATURN_LEFT_X)
            mx -= spine_extra;
        /* a thick case: its parts deeper about its middle (the CD stays as thin, on its tray: disc_point) */
        if (vpart[i] < CASE_PARTS)
            mz = p[2] * case_thick;
        if (launch_on)
        {
            if (vpart[i] == PART_PROMO || vpart[i] == PART_FRONT)
                lid_point(mx, p[1], mz, &mx, &my, &mz);
            else if (vpart[i] == PART_DISC_TOP || vpart[i] == PART_DISC_BOTTOM)
                disc_point(p[0], p[1], p[2], &mx, &my, &mz);
        }
        if (vpart[i] == PART_INNER)
        {
            my = tray_y(my);
            /* a HuCard's tray: no hub (the CD's, raised in the middle of the bed) */
            if (hucard && p[2] > HUB_Z && fabsf(p[0] - HUB_X) < 4.0f && fabsf(p[1]) < 4.0f)
                mz = TRAY_Z * case_thick;
        }
        else if (vpart[i] < CASE_PARTS)
            my = case_floor + (my - case_floor) * case_stretch;
        else if (!launch_on) /* the CD at rest (disc_point moves it when the case is launched) */
            my += disc_dy, mz += disc_dz;
        turn_point(mx, my, mz, &o->x, &o->y, &o->z);
        o->h = o->y - case_floor;
        float persp = VIEW_DISTANCE / (VIEW_DISTANCE - o->z);
        o->sx = cx + o->x * scale * persp + EYE_DX(scale, persp);
        o->sy = cy - o->y * scale * persp;
        /* the same point turned over the table's plane */
        Pt *m = &mirrored[i];
        *m = *o;
        m->y = case_floor - o->h;
        m->sy = cy - m->y * scale * persp;
    }
    const float alpha = ((tint >> 24) & 0xff) / 255.0f;
    float ax, ay, az, bx, by, bz;
    turn_point(1.0f, 0.0f, 0.0f, &ax, &ay, &az);
    turn_point(0.0f, 0.0f, 0.0f, &bx, &by, &bz);
    const bool disc_last = launch_on && !launch_tray && launch_open > 0.55f && az >= bz - 0.001f;
    if (draw_style == 1)
    {
        draw_dvd_case(pts, mirrored, cover, tint, cx, cy, scale, reflection, disc_last, c, s);
        launch_on = false;
        launch_open = launch_spin = 0.0f;
        view_distance = VIEW_DISTANCE_BASE;
        return;
    }
    if (reflection)
    {
        /* the image in the table: the case turned over its plane, fading out with height; the CD, once the lid is
         * open, is in it too (in the same order as over the table) */
        const Mirror mirror = {case_h * case_stretch * 0.55f, 0.34f};
        const bool disc_out = launch_on && !launch_tray && launch_open > 0.01f && !hucard; /* a HuCard: none */
        draw_part(PART_BACK, mirrored, cover, tint, &mirror);
        draw_part(PART_INNER, mirrored, cover, tint, &mirror);
        if (disc_out && !disc_last)
        {
            draw_cd(mirrored, cover, tint, cx, cy, scale, &mirror, false);
        }
        draw_part(PART_PROMO, mirrored, cover, tint, &mirror);
        draw_part(PART_FRONT, mirrored, cover, tint, &mirror);
        draw_saturn_spines(tint, &mirror, cx, cy, scale);
        if (disc_out && disc_last)
        {
            draw_cd(mirrored, cover, tint, cx, cy, scale, &mirror, false);
        }
        if (floor_shadow_strength > 0.0f)
            draw_contact_shadow(c, s, cx, cy, scale, alpha * floor_shadow_strength);
    }
    if (c < 0.0f)
    {
        /* turned round (case3d_turn_round): the back nearest, drawn last */
        draw_part(PART_FRONT, pts, cover, tint, NULL);
        draw_part(PART_PROMO, pts, cover, tint, NULL);
        draw_part(PART_INNER, pts, cover, tint, NULL);
        draw_part(PART_BACK, pts, cover, tint, NULL);
        jewel_case_art(tint, cx, cy, scale);
        draw_saturn_spines(tint, NULL, cx, cy, scale);
        launch_on = false;
        launch_open = launch_spin = 0.0f;
        view_distance = VIEW_DISTANCE_BASE;
        return;
    }
    draw_part(PART_BACK, pts, cover, tint, NULL);
    draw_part(PART_INNER, pts, cover, tint, NULL);
    /* the CD sits on the tray, behind the lid; once it lifts it is over the ribbed strip at the case's left */
    const bool strip_first = launch_on && !launch_tray && launch_open > 0.08f;
    if (strip_first)
        draw_plastic(tint, cx, cy, scale, alpha, true, false);
    if (launch_on && !disc_last)
        draw_disc(pts, cover, tint, cx, cy, scale);
    draw_part(PART_PROMO, pts, cover, tint, NULL);
    draw_part(PART_FRONT, pts, cover, tint, NULL);
    if (!launch_on)
        jewel_case_art(tint, cx, cy, scale); /* the spine, seen at a turn */
    draw_saturn_spines(tint, NULL, cx, cy, scale);
    if (disc_last)
        draw_disc(pts, cover, tint, cx, cy, scale);
    draw_plastic(tint, cx, cy, scale, alpha, !strip_first, true);
    launch_on = false;
    launch_open = launch_spin = 0.0f;
    view_distance = VIEW_DISTANCE_BASE;
}

void case3d_stereo_push(float pixels)
{
    push_next = pixels;
}

void case3d_draw(PlatTexture *cover, float cx, float cy, float h, float yaw, float pitch, uint32_t tint,
                 bool reflection)
{
    const float push = push_next;
    push_next = 0.0f;
    if (!plat_draw_eyes())
    {
        eye_shift = eye_push = 0.0f;
        draw_view(cover, cx, cy, h, yaw, pitch, tint, reflection);
        return;
    }
    /* the TV's case, then each eye's: what the draw takes for this case alone (the *_next settings, the launch) is
     * put back before each */
    PlatTexture *const disc_art_was = disc_art_next, *const back_art_was = back_art_next,
                       *const spine_art_was = spine_art_next, *const top_art_was = top_art_next;
    const bool disc_wait_was = disc_wait_next, back_was = back_next, hucard_was = hucard_next, matte_was = matte_next;
    const int box_was = box_next, cart_was = cart_next;
    const bool launch_on_was = launch_on, launch_tray_was = launch_tray;
    const float launch_open_was = launch_open, launch_spin_was = launch_spin;
    static const int views[3] = {PLAT_VIEW_TV, PLAT_VIEW_LEFT, PLAT_VIEW_RIGHT};
    for (int i = 0; i < 3; ++i)
    {
        disc_art_next = disc_art_was, back_art_next = back_art_was, spine_art_next = spine_art_was;
        top_art_next = top_art_was, disc_wait_next = disc_wait_was, back_next = back_was, hucard_next = hucard_was;
        matte_next = matte_was, box_next = box_was, cart_next = cart_was;
        launch_on = launch_on_was, launch_tray = launch_tray_was, launch_open = launch_open_was;
        launch_spin = launch_spin_was;
        const float side = i == 0 ? 0.0f : i == 1 ? -0.5f : 0.5f;
        eye_shift = side * EYE_SEPARATION;
        eye_push = side * push; /* further back: the left eye's picture to the left, the right eye's to the right */
        plat_draw_view(views[i]);
        draw_view(cover, cx, cy, h, yaw, pitch, tint, reflection);
    }
    plat_draw_view(PLAT_VIEW_ALL);
    eye_shift = eye_push = 0.0f;
}
