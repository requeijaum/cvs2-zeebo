#include "GLES_1x.h"
#include "gles/gl.h"
#include "cvs2_rd_gles.h"
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
#include "AEEStdLib.h"
#endif

/* GLES 1.0-CM backend for the Zeebo's RD_FRAME lists.
 * Handles textured RD_TRI lists and stable far-to-near RD_TRANS ordering.
 * Native 16-bit/paletted paths, deep-triangle splitting, offset colour and fog remain open. */

#define RD_GLES_TEX_CACHE 32

typedef struct {
    const RD_TEXTURE *t;
    int palette;
    uint32_t serial;
    GLuint name;
    int width, height, format, tex_alpha;
} RD_GLES_TEX;

static RD_GLES_TEX tex_cache[RD_GLES_TEX_CACHE];
static int tex_next;
static uint32_t trans_keys[RD_MAX_TRIS];
static uint16_t trans_order[RD_MAX_TRIS];
static uint16_t trans_tmp[RD_MAX_TRIS];
static uint32_t trans_hist[256];
static uint32_t trans_sort_calls;
static uint32_t trans_sorted_tris;
static uint32_t trans_sort_peak;
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
static uint32_t projection_diag_frames;
#endif

static uint32_t rd_gles_float_bits(float value)
{
    union { float f; uint32_t u; } bits;
    bits.f = value;
    return bits.u;
}

static int rd_gles_usable_z(uint32_t bits)
{
    return bits - 1u < 0x7149F2CAu - 1u; /* positive, finite, below 1e30 */
}

/* Match rd_gl1.c: key each triangle by the midpoint of its nearest/farthest 1/w. */
static uint32_t rd_gles_trans_key(const RD_TRI *t)
{
    uint32_t a = rd_gles_float_bits(t->v[0].z);
    uint32_t b = rd_gles_float_bits(t->v[1].z);
    uint32_t c = rd_gles_float_bits(t->v[2].z);
    uint32_t lo, hi;
    union { float f; uint32_t u; } low, high;
    if (!rd_gles_usable_z(a) || !rd_gles_usable_z(b) || !rd_gles_usable_z(c)) {
        return 0;
    }
    lo = a < b ? a : b;
    hi = a > b ? a : b;
    lo = c < lo ? c : lo;
    hi = c > hi ? c : hi;
    low.u = lo;
    high.u = hi;
    return rd_gles_float_bits((low.f + high.f) * 0.5f);
}

/* Stable LSD radix sort: ascending 1/w is far-to-near, ties keep submit order. */
static int rd_gles_sort_trans(const RD_TRI *tris, int n)
{
    uint16_t *src = trans_order, *dst = trans_tmp, *swap;
    int i, pass, bucket;
    if (n < 2 || n > RD_MAX_TRIS) {
        return 0;
    }
    trans_sort_calls++;
    trans_sorted_tris += (uint32_t)n;
    if ((uint32_t)n > trans_sort_peak) {
        trans_sort_peak = (uint32_t)n;
    }
    for (i = 0; i < n; i++) {
        trans_order[i] = (uint16_t)i;
        trans_keys[i] = rd_gles_trans_key(&tris[i]);
    }
    for (pass = 0; pass < 4; pass++) {
        unsigned shift = (unsigned)pass * 8u;
        uint32_t sum = 0;
        for (bucket = 0; bucket < 256; bucket++) {
            trans_hist[bucket] = 0;
        }
        for (i = 0; i < n; i++) {
            uint32_t key = trans_keys[src[i]];
            trans_hist[(key >> shift) & 255u]++;
        }
        for (bucket = 0; bucket < 256; bucket++) {
            uint32_t count = trans_hist[bucket];
            trans_hist[bucket] = sum;
            sum += count;
        }
        for (i = 0; i < n; i++) {
            uint16_t index = src[i];
            uint32_t key = trans_keys[index];
            dst[trans_hist[(key >> shift) & 255u]++] = index;
        }
        swap = src;
        src = dst;
        dst = swap;
    }
    if (src != trans_order) {
        memcpy(trans_order, src, (size_t)n * sizeof trans_order[0]);
    }
    return 1;
}

static void *rd_malloc(unsigned int n)
{
    extern void *malloc(unsigned int);
    return malloc(n);
}

static void rd_free(void *p)
{
    extern void free(void *);
    free(p);
}

static const uint8_t five_to_8[32] = {
    0, 8, 16, 24, 32, 41, 49, 57, 65, 74, 82, 90, 98, 106, 115, 123,
    131, 139, 148, 156, 164, 172, 180, 189, 197, 205, 213, 222, 230, 238, 246, 255
};

static GLuint rd_gles_texture(const RD_TEXTURE *t, int palette, int tex_alpha,
                              const uint32_t *pal)
{
    RD_GLES_TEX *slot = NULL;
    uint8_t *rgba;
    int i, n, w = t->width, h = t->height;
    uint32_t serial = t->serial;

    if (t == NULL || t->texels == NULL || w < 1 || h < 1) {
        return 0;
    }
    for (i = 0; i < RD_GLES_TEX_CACHE; i++) {
        if (tex_cache[i].t == t && tex_cache[i].palette == palette &&
            tex_cache[i].serial == serial && tex_cache[i].width == w &&
            tex_cache[i].height == h && tex_cache[i].format == t->format &&
            tex_cache[i].tex_alpha == tex_alpha) {
            return tex_cache[i].name;
        }
    }
    for (i = 0; i < RD_GLES_TEX_CACHE; i++) {
        if (tex_cache[i].name == 0) {
            slot = &tex_cache[i];
            break;
        }
    }
    if (slot == NULL) {
        slot = &tex_cache[tex_next++ % RD_GLES_TEX_CACHE];
        if (slot->name != 0) {
            glDeleteTextures(1, &slot->name);
        }
    }
    n = w * h;
    rgba = (uint8_t *)rd_malloc((unsigned int)n * 4u);
    if (rgba == NULL) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        uint32_t p = 0;
        uint8_t r = 255, g = 255, b = 255, a = 255;
        if (t->format == RD_ARGB1555 || t->format == RD_RGB565 || t->format == RD_ARGB4444) {
            const uint8_t *s = (const uint8_t *)t->texels;
            p = (uint32_t)s[i * 2] | ((uint32_t)s[i * 2 + 1] << 8);
            if (t->format == RD_ARGB1555) {
                a = (p & 0x8000) ? 255 : 0;
                r = five_to_8[(p >> 10) & 31];
                g = five_to_8[(p >> 5) & 31];
                b = five_to_8[p & 31];
            } else if (t->format == RD_RGB565) {
                r = five_to_8[(p >> 11) & 31];
                g = (uint8_t)(((p >> 5) & 63) * 255 / 63);
                b = five_to_8[p & 31];
            } else {
                a = (uint8_t)(((p >> 12) & 15) * 17);
                r = (uint8_t)(((p >> 8) & 15) * 17);
                g = (uint8_t)(((p >> 4) & 15) * 17);
                b = (uint8_t)((p & 15) * 17);
            }
        } else if (t->format == RD_PAL4 || t->format == RD_PAL8) {
            const uint8_t *s = (const uint8_t *)t->texels;
            int idx = t->format == RD_PAL4 ? (s[i] & 15) : s[i];
            uint32_t c = pal != NULL ? pal[(palette + idx) & 1023] : 0xFFFFFFFFu;
            r = (uint8_t)((c >> 16) & 255);
            g = (uint8_t)((c >> 8) & 255);
            b = (uint8_t)(c & 255);
            a = (uint8_t)((c >> 24) & 255);
        }
        if (!tex_alpha) {
            a = 255;
        }
        rgba[i * 4 + 0] = r;
        rgba[i * 4 + 1] = g;
        rgba[i * 4 + 2] = b;
        rgba[i * 4 + 3] = a;
    }
    if (slot->name == 0) {
        glGenTextures(1, &slot->name);
    }
    glBindTexture(GL_TEXTURE_2D, slot->name);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    rd_free(rgba);
    slot->t = t;
    slot->palette = palette;
    slot->serial = serial;
    slot->width = w;
    slot->height = h;
    slot->format = t->format;
    slot->tex_alpha = tex_alpha;
    return slot->name;
}

static void rd_gles_state(const RD_STATE *s, int list, int textured)
{
    static const GLenum src_factor[8] = {
        GL_ZERO, GL_ONE, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR,
        GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA
    };
    static const GLenum dst_factor[8] = {
        GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR,
        GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA
    };
    int blend = list != RD_OPAQUE && !(s->src == RD_ONE && s->dst == RD_ZERO);
    GLenum env_mode = GL_MODULATE;

    switch (s->shading) {
    case RD_DECAL: env_mode = GL_REPLACE; break;
    case RD_DECAL_ALPHA: env_mode = GL_DECAL; break;
    case RD_MODULATE:
    case RD_MODULATE_ALPHA:
    default: env_mode = GL_MODULATE; break;
    }

    if (blend) {
        glEnable(GL_BLEND);
        glBlendFunc(src_factor[s->src & 7], dst_factor[s->dst & 7]);
    } else {
        glDisable(GL_BLEND);
    }
    glEnable(GL_DEPTH_TEST);
    if (list == RD_OPAQUE) {
        glDepthFunc(GL_NEVER + (GLenum)(s->depth & 7));
        glDepthMask((GLboolean)(s->zwrite ? 1 : 0));
    } else {
        glDepthFunc(GL_GEQUAL);
        glDepthMask((GLboolean)(list == RD_PUNCH ? 1 : 0));
    }
    if (list == RD_PUNCH) {
        glEnable(GL_ALPHA_TEST);
        glAlphaFuncx(GL_GEQUAL, 0x8000); /* 0.5 in 16.16: cutout threshold >= 128/255 */
    } else {
        glDisable(GL_ALPHA_TEST);
    }
    if (textured) {
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexEnvx(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, env_mode);
    } else {
        glDisable(GL_TEXTURE_2D);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    }
}

static uint32_t rd_gles_plane_argb(uint32_t tl, uint32_t tr, uint32_t bl)
{
    uint32_t out = 0;
    int shift;
    for (shift = 0; shift < 32; shift += 8) {
        int c = (int)((tr >> shift) & 255u) + (int)((bl >> shift) & 255u) -
                (int)((tl >> shift) & 255u);
        if (c < 0) c = 0;
        if (c > 255) c = 255;
        out |= (uint32_t)c << shift;
    }
    return out;
}

#define RD_GLES_GUARD 1200.0f
/* Keeps reciprocal W finite; this is not the game's near-plane value. */
#define RD_GLES_NEAR_Z 1e-30f
#define RD_GLES_CLIP_CAP 12
#define RD_GLES_MAX_VERTS ((RD_GLES_CLIP_CAP - 2) * 3)
#define RD_GLES_DEPTH_UNITS 65535.0f
#define RD_GLES_DEPTH_SLOT 4.0f

typedef struct {
    float x, y, z, u, v;
    float color[4];
} RD_GLES_CLIP_VERTEX;

static float rd_gles_clip_distance(const RD_GLES_CLIP_VERTEX *v, int plane)
{
    switch (plane) {
    case 0: return v->z - RD_GLES_NEAR_Z;
    case 1: return v->x + RD_GLES_GUARD;
    case 2: return RD_GLES_GUARD - v->x;
    case 3: return v->y + RD_GLES_GUARD;
    default: return RD_GLES_GUARD - v->y;
    }
}

static void rd_gles_clip_mix(const RD_GLES_CLIP_VERTEX *a,
                             const RD_GLES_CLIP_VERTEX *b,
                             float t, RD_GLES_CLIP_VERTEX *out)
{
    float z = a->z + (b->z - a->z) * t;
    float wa = a->z * (1.0f - t), wb = b->z * t;
    int c;
    out->x = a->x + (b->x - a->x) * t;
    out->y = a->y + (b->y - a->y) * t;
    out->z = z;
    if (z > 0.0f) {
        out->u = (a->u * wa + b->u * wb) / z;
        out->v = (a->v * wa + b->v * wb) / z;
        for (c = 0; c < 4; c++) {
            out->color[c] = (a->color[c] * wa + b->color[c] * wb) / z;
        }
    } else {
        out->u = out->v = 0.0f;
        for (c = 0; c < 4; c++) out->color[c] = 0.0f;
    }
}

/* Clip in screen space with perspective-correct attributes before GL_FIXED conversion. */
static int rd_gles_clip_scene_triangle(const RD_TRI *t, const RD_STATE *s,
                                       RD_GLES_CLIP_VERTEX out[RD_GLES_CLIP_CAP])
{
    static RD_GLES_CLIP_VERTEX a[RD_GLES_CLIP_CAP], b[RD_GLES_CLIP_CAP];
    int n = 3, i, plane;
    for (i = 0; i < 3; i++) {
        const RD_VTX *p = &t->v[i];
        uint32_t c = s->flat ? t->v[2].base : p->base;
        float u = p->u, v = p->v;
        if (!(p->x >= -1e30f && p->x <= 1e30f &&
              p->y >= -1e30f && p->y <= 1e30f &&
              p->z >= -1e30f && p->z <= 1e30f &&
              u >= -32767.0f && u <= 32767.0f &&
              v >= -32767.0f && v <= 32767.0f)) return 0;
        if (s->uv_mode & 8) u = 1.0f - u;
        if (s->uv_mode & 4) v = 1.0f - v;
        a[i].x = p->x;
        a[i].y = p->y;
        a[i].z = p->z;
        a[i].u = u;
        a[i].v = v;
        a[i].color[0] = (float)((c >> 16) & 255);
        a[i].color[1] = (float)((c >> 8) & 255);
        a[i].color[2] = (float)(c & 255);
        a[i].color[3] = (float)((c >> 24) & 255);
    }
    for (plane = 0; plane < 5; plane++) {
        int m = 0;
        RD_GLES_CLIP_VERTEX prev = a[n - 1];
        float dp = rd_gles_clip_distance(&prev, plane);
        int prev_in = dp >= 0.0f;
        for (i = 0; i < n; i++) {
            RD_GLES_CLIP_VERTEX curr = a[i];
            float dc = rd_gles_clip_distance(&curr, plane);
            int curr_in = dc >= 0.0f;
            if (prev_in != curr_in && m < RD_GLES_CLIP_CAP) {
                float denom = dp - dc;
                if (denom != 0.0f) {
                    rd_gles_clip_mix(&prev, &curr, dp / denom, &b[m++]);
                }
            }
            if (curr_in && m < RD_GLES_CLIP_CAP) b[m++] = curr;
            prev = curr;
            dp = dc;
            prev_in = curr_in;
        }
        n = m;
        if (n < 3) return 0;
        for (i = 0; i < n; i++) a[i] = b[i];
    }
    for (i = 0; i < n; i++) out[i] = a[i];
    return n;
}

static GLubyte rd_gles_byte(float c)
{
    if (!(c > 0.0f)) return 0;
    if (c >= 255.0f) return 255;
    return (GLubyte)(c + 0.5f);
}

void cvs2_rd_gles_draw_frame(const RD_FRAME *f, const uint32_t *palette)
{
    static GLfixed xyz[RD_GLES_MAX_VERTS * 4];
    static GLfixed uv[RD_GLES_MAX_VERTS * 2];
    static GLubyte rgba[RD_GLES_MAX_VERTS * 4];
    int list, i, scene_projection = 0;
    float scene_z_min = 1e30f, scene_z_max = 0.0f;
    float scene_depth_lo, scene_depth_scale;
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
    uint32_t diag_scene = 0, diag_kept = 0, diag_rejected = 0;
    uint32_t diag_z_small = 0, diag_z_reject = 0, diag_z_vertices = 0;
    uint32_t diag_w_sub_lsb = 0, diag_w_zero = 0, diag_xy_zero = 0;
    float diag_min_x = RD_GLES_GUARD, diag_max_x = -RD_GLES_GUARD;
    float diag_min_y = RD_GLES_GUARD, diag_max_y = -RD_GLES_GUARD;
#endif

    if (f == NULL) {
        return;
    }
    /* Cheap frame range; per-triangle guard clipping happens once in the draw pass. */
    for (list = 0; list < RD_LISTS; list++) {
        const RD_TRI *tris = f->tris[list];
        int ti, vi;
        for (ti = 0; tris != NULL && ti < f->ntris[list]; ti++) {
            uint16_t st = tris[ti].state;
            if (st >= (uint16_t)f->nstates || f->states[st].origin != RD_SCENE) continue;
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
            diag_scene++;
#endif
            for (vi = 0; vi < 3; vi++) {
                float z = tris[ti].v[vi].z;
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
                diag_z_vertices++;
                if (z > 0.0f && z < 0.000244140625f) diag_z_small++;
                if (!(z >= RD_GLES_NEAR_Z && z <= 1e30f)) diag_z_reject++;
#endif
                if (z >= RD_GLES_NEAR_Z && z < 1e30f) {
                    if (z < scene_z_min) scene_z_min = z;
                    if (z > scene_z_max) scene_z_max = z;
                }
            }
        }
    }
    if (!(scene_z_min < 1e30f && scene_z_max >= scene_z_min)) {
        scene_z_min = RD_GLES_NEAR_Z;
        scene_z_max = scene_z_min + 1.0f;
    } else if (!(scene_z_max > scene_z_min)) {
        scene_z_max = scene_z_min + 1.0f;
    }
    scene_depth_lo = RD_GLES_DEPTH_SLOT / RD_GLES_DEPTH_UNITS;
    scene_depth_scale = ((RD_GLES_DEPTH_UNITS - 2.0f * RD_GLES_DEPTH_SLOT) /
                         RD_GLES_DEPTH_UNITS) / (scene_z_max - scene_z_min);
    glDisable(GL_FOG);
    glDisable(GL_LIGHTING);
    glShadeModel(GL_SMOOTH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrthox(0, 640 << 16, 480 << 16, 0, -(1 << 16), 1 << 16);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);

    {
        static const uint8_t order[6] = { 0, 1, 2, 1, 3, 2 };
        RD_VTX bg[4];
        bg[0] = f->background[0];
        bg[1] = f->background[1];
        bg[2] = f->background[2];
        bg[3] = bg[0];
        bg[3].x = bg[1].x + bg[2].x - bg[0].x;
        bg[3].y = bg[1].y + bg[2].y - bg[0].y;
        bg[3].z = bg[1].z + bg[2].z - bg[0].z;
        bg[3].base = rd_gles_plane_argb(bg[0].base, bg[1].base, bg[2].base);

        glDisable(GL_BLEND);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_DEPTH_TEST);
        glDepthMask((GLboolean)0);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        for (i = 0; i < 6; i++) {
            const RD_VTX *p = &bg[order[i]];
            uint32_t c = p->base;
            xyz[i * 3 + 0] = (GLfixed)(p->x * 65536.0f);
            xyz[i * 3 + 1] = (GLfixed)(p->y * 65536.0f);
            xyz[i * 3 + 2] = 0;
            rgba[i * 4 + 0] = (GLubyte)((c >> 16) & 255);
            rgba[i * 4 + 1] = (GLubyte)((c >> 8) & 255);
            rgba[i * 4 + 2] = (GLubyte)(c & 255);
            rgba[i * 4 + 3] = (GLubyte)(c >> 24);
        }
        glVertexPointer(3, GL_FIXED, 0, xyz);
        glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgba);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glEnable(GL_DEPTH_TEST);
    }

#ifdef CVS2Z_RENDER_DIAG_SCREEN_SCENE
    {
        static const GLubyte solid[RD_LISTS][3] = {
            { 32, 96, 255 }, { 0, 255, 0 }, { 255, 48, 32 }
        };
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrthox(0, 640 << 16, 480 << 16, 0, -(1 << 16), 1 << 16);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glDisable(GL_BLEND);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glDepthMask((GLboolean)0);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        for (list = 0; list < RD_LISTS; list++) {
            const RD_TRI *tris = f->tris[list];
            for (i = 0; tris != NULL && i < f->ntris[list]; i++) {
                const RD_TRI *t = &tris[i];
                const RD_STATE *s;
                static RD_GLES_CLIP_VERTEX clipped[RD_GLES_CLIP_CAP];
                int clipped_n, draw_n = 0, fan, j;
                if (t->state >= (uint16_t)f->nstates) continue;
                s = &f->states[t->state];
                if (s->origin != RD_SCENE) continue;
                clipped_n = rd_gles_clip_scene_triangle(t, s, clipped);
                if (clipped_n < 3) continue;
                for (fan = 1; fan < clipped_n - 1; fan++) {
                    int source[3] = { 0, fan, fan + 1 };
                    for (j = 0; j < 3; j++) {
                        const RD_GLES_CLIP_VERTEX *p = &clipped[source[j]];
                        xyz[draw_n * 3 + 0] = (GLfixed)(p->x * 65536.0f);
                        xyz[draw_n * 3 + 1] = (GLfixed)(p->y * 65536.0f);
                        xyz[draw_n * 3 + 2] = 0;
                        rgba[draw_n * 4 + 0] = solid[list][0];
                        rgba[draw_n * 4 + 1] = solid[list][1];
                        rgba[draw_n * 4 + 2] = solid[list][2];
                        rgba[draw_n * 4 + 3] = 255;
                        draw_n++;
                    }
                }
                glVertexPointer(3, GL_FIXED, 0, xyz);
                glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgba);
                glDrawArrays(GL_TRIANGLES, 0, draw_n);
            }
        }
    }
#endif

    for (list = 0; list < RD_LISTS; list++) {
        const RD_TRI *tris = f->tris[list];
        int n = f->ntris[list];
        int ordered;
        if (tris == NULL || n <= 0) {
            continue;
        }
        ordered = list == RD_TRANS ? rd_gles_sort_trans(tris, n) : 0;
        for (i = 0; i < n; i++) {
            const RD_TRI *t = &tris[ordered ? trans_order[i] : i];
            const RD_STATE *s;
            GLuint texname = 0;
            static RD_GLES_CLIP_VERTEX clipped[RD_GLES_CLIP_CAP];
            int v, clipped_n = 0;
            if (t->state >= (uint16_t)f->nstates) {
                continue;
            }
            s = &f->states[t->state];
#ifdef CVS2Z_RENDER_DIAG_SCREEN_SCENE
            if (s->origin == RD_SCENE) continue;
#endif
            if (s->origin == RD_SCENE) {
                clipped_n = rd_gles_clip_scene_triangle(t, s, clipped);
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
                if (clipped_n < 3) {
                    diag_rejected++;
                    continue;
                }
                diag_kept++;
                for (v = 0; v < clipped_n; v++) {
                    if (clipped[v].x < diag_min_x) diag_min_x = clipped[v].x;
                    if (clipped[v].x > diag_max_x) diag_max_x = clipped[v].x;
                    if (clipped[v].y < diag_min_y) diag_min_y = clipped[v].y;
                    if (clipped[v].y > diag_max_y) diag_max_y = clipped[v].y;
                }
#else
                if (clipped_n < 3) continue;
#endif
            }
            if (s->origin == RD_SCENE && !scene_projection) {
                glMatrixMode(GL_PROJECTION);
                glLoadIdentity();
                glMatrixMode(GL_MODELVIEW);
                glLoadIdentity();
                scene_projection = 1;
            } else if (s->origin != RD_SCENE && scene_projection) {
                glMatrixMode(GL_PROJECTION);
                glLoadIdentity();
                glOrthox(0, 640 << 16, 480 << 16, 0, -(1 << 16), 1 << 16);
                glMatrixMode(GL_MODELVIEW);
                glLoadIdentity();
                scene_projection = 0;
            }
#ifdef CVS2Z_RENDER_DIAG_SOLID_SCENE
            if (s->origin == RD_SCENE) {
                texname = 0;
            } else
#endif
            if (s->tex != NULL) {
                texname = rd_gles_texture(s->tex, s->palette, s->tex_alpha, palette);
                if (texname != 0) {
                    glBindTexture(GL_TEXTURE_2D, texname);
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                                    s->bilinear ? GL_LINEAR : GL_NEAREST);
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                                    s->bilinear ? GL_LINEAR : GL_NEAREST);
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
                                    (s->uv_mode & 2) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
                                    (s->uv_mode & 1) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
                }
            }
            rd_gles_state(s, list, texname != 0);
#ifdef CVS2Z_RENDER_DIAG_SOLID_SCENE
            if (s->origin == RD_SCENE) {
                glDisable(GL_BLEND);
                glDisable(GL_ALPHA_TEST);
                glDisable(GL_TEXTURE_2D);
                glDisable(GL_CULL_FACE);
                glDisable(GL_DEPTH_TEST);
                glDepthMask((GLboolean)0);
            }
#endif
            if (s->origin != RD_SCENE) {
                /* Screen-space lists are painter-ordered after the 3D scene. */
                glDisable(GL_DEPTH_TEST);
                glDepthMask((GLboolean)0);
            }
            if (s->origin == RD_SCENE) {
                float max_w = 0.0f, scale;
                int j, draw_n = 0;
                for (v = 0; v < clipped_n; v++) {
                    float w = 1.0f / clipped[v].z;
                    if (w > max_w) max_w = w;
                }
                scale = max_w > 8.0f ? 8.0f / max_w : 1.0f;
                for (v = 1; v < clipped_n - 1; v++) {
                    for (j = 0; j < 3; j++) {
                        int ci = j == 0 ? 0 : (j == 1 ? v : v + 1);
                        const RD_GLES_CLIP_VERTEX *p = &clipped[ci];
                        float w = (1.0f / p->z) * scale;
                        float x_ndc = p->x / 320.0f - 1.0f;
                        float y_ndc = 1.0f - p->y / 240.0f;
                        float depth = scene_depth_lo + (p->z - scene_z_min) * scene_depth_scale;
                        float z_ndc;
                        GLfixed x_fixed, y_fixed, z_fixed, w_fixed;
                        if (depth < 0.0f) depth = 0.0f;
                        if (depth > 1.0f) depth = 1.0f;
                        z_ndc = depth * 2.0f - 1.0f;
                        x_fixed = (GLfixed)(x_ndc * w * 65536.0f);
                        y_fixed = (GLfixed)(y_ndc * w * 65536.0f);
                        z_fixed = (GLfixed)(z_ndc * w * 65536.0f);
                        w_fixed = (GLfixed)(w * 65536.0f);
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
                        if (w * 65536.0f < 1.0f) diag_w_sub_lsb++;
                        if (w_fixed == 0) diag_w_zero++;
                        if (w_fixed == 0 &&
                            ((x_ndc < -0.01f || x_ndc > 0.01f) ||
                             (y_ndc < -0.01f || y_ndc > 0.01f))) diag_xy_zero++;
#endif
                        xyz[draw_n * 4 + 0] = x_fixed;
                        xyz[draw_n * 4 + 1] = y_fixed;
                        xyz[draw_n * 4 + 2] = z_fixed;
                        xyz[draw_n * 4 + 3] = w_fixed;
                        uv[draw_n * 2 + 0] = (GLfixed)(p->u * 65536.0f);
                        uv[draw_n * 2 + 1] = (GLfixed)(p->v * 65536.0f);
#ifdef CVS2Z_RENDER_DIAG_SOLID_SCENE
                        rgba[draw_n * 4 + 0] = list == RD_TRANS ? 0 : 255;
                        rgba[draw_n * 4 + 1] = list == RD_PUNCH ? 0 : 255;
                        rgba[draw_n * 4 + 2] = list == RD_OPAQUE ? 255 : 0;
                        rgba[draw_n * 4 + 3] = 255;
#else
                        rgba[draw_n * 4 + 0] = rd_gles_byte(p->color[0]);
                        rgba[draw_n * 4 + 1] = rd_gles_byte(p->color[1]);
                        rgba[draw_n * 4 + 2] = rd_gles_byte(p->color[2]);
                        rgba[draw_n * 4 + 3] = (GLubyte)(texname != 0 && s->shading == RD_MODULATE ? 255 :
                                                          (s->use_alpha ? rd_gles_byte(p->color[3]) : 255));
#endif
                        draw_n++;
                    }
                }
                glVertexPointer(4, GL_FIXED, 0, xyz);
                glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgba);
                if (texname != 0) glTexCoordPointer(2, GL_FIXED, 0, uv);
                glDrawArrays(GL_TRIANGLES, 0, draw_n);
            } else {
                for (v = 0; v < 3; v++) {
                    const RD_VTX *p = &t->v[v];
                    uint32_t c = s->flat ? t->v[2].base : p->base;
                    float u = p->u, vv = p->v;
                    if (s->uv_mode & 8) u = 1.0f - u;
                    if (s->uv_mode & 4) vv = 1.0f - vv;
                    xyz[v * 3 + 0] = (GLfixed)(p->x * 65536.0f);
                    xyz[v * 3 + 1] = (GLfixed)(p->y * 65536.0f);
                    xyz[v * 3 + 2] = (GLfixed)(-p->z * 4096.0f);
                    uv[v * 2 + 0] = (GLfixed)(u * 65536.0f);
                    uv[v * 2 + 1] = (GLfixed)(vv * 65536.0f);
                    rgba[v * 4 + 0] = (GLubyte)((c >> 16) & 255);
                    rgba[v * 4 + 1] = (GLubyte)((c >> 8) & 255);
                    rgba[v * 4 + 2] = (GLubyte)(c & 255);
                    rgba[v * 4 + 3] = (GLubyte)(texname != 0 && s->shading == RD_MODULATE ? 255 :
                                               (s->use_alpha ? (c >> 24) : 255));
                }
                glVertexPointer(3, GL_FIXED, 0, xyz);
                glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgba);
                if (texname != 0) glTexCoordPointer(2, GL_FIXED, 0, uv);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
        }
    }
#ifdef CVS2Z_RENDER_DIAG_PROJECTION
    if ((projection_diag_frames++ % 140u) == 0) {
        DBGPRINTF("cvs2z-proj: frame=%lu scene=%lu keep=%lu reject=%lu zsmall=%lu zbad=%lu/%lu wsub=%lu wzero=%lu xyzero=%lu bbox=%d,%d-%d,%d z=%08lx..%08lx",
                  (unsigned long)projection_diag_frames, (unsigned long)diag_scene,
                  (unsigned long)diag_kept, (unsigned long)diag_rejected,
                  (unsigned long)diag_z_small, (unsigned long)diag_z_reject,
                  (unsigned long)diag_z_vertices, (unsigned long)diag_w_sub_lsb,
                  (unsigned long)diag_w_zero, (unsigned long)diag_xy_zero,
                  (int)diag_min_x, (int)diag_min_y, (int)diag_max_x, (int)diag_max_y,
                  (unsigned long)rd_gles_float_bits(scene_z_min),
                  (unsigned long)rd_gles_float_bits(scene_z_max));
    }
#endif
    if (scene_projection) {
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrthox(0, 640 << 16, 480 << 16, 0, -(1 << 16), 1 << 16);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDepthMask(GL_TRUE);
}

void cvs2_rd_gles_reset(void)
{
    int i;
    for (i = 0; i < RD_GLES_TEX_CACHE; i++) {
        if (tex_cache[i].name != 0) {
            glDeleteTextures(1, &tex_cache[i].name);
        }
        tex_cache[i].t = NULL;
        tex_cache[i].palette = 0;
        tex_cache[i].serial = 0;
        tex_cache[i].name = 0;
        tex_cache[i].width = 0;
        tex_cache[i].height = 0;
        tex_cache[i].format = 0;
        tex_cache[i].tex_alpha = 0;
    }
    tex_next = 0;
    trans_sort_calls = 0;
    trans_sorted_tris = 0;
    trans_sort_peak = 0;
}

void cvs2_rd_gles_sort_stats(uint32_t *sort_calls, uint32_t *sorted_tris, uint32_t *peak_tris)
{
    if (sort_calls != NULL) *sort_calls = trans_sort_calls;
    if (sorted_tris != NULL) *sorted_tris = trans_sorted_tris;
    if (peak_tris != NULL) *peak_tris = trans_sort_peak;
}
