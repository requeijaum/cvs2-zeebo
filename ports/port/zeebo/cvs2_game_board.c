#include "AEEStdLib.h"
#include "naomi_host.h"
#include "nl.h"
#include "coro.h"
#include "cvs2_ram_brew.h"
#include "../render/rd_list.h"
#include "cvs2_rd_gles.h"
#ifdef CVS2Z_STAGE_DIAG
#include "work.h"
extern float nl_cnv_proj_pers[16];
extern float nl_projectMatrixWidth, nl_projectMatrixHeight;
extern float nl_focusX, nl_focusY, nl_focus;
extern unsigned char nl_objput_param[0x2c];
const float *nl_xmtrx(void);
const float *nl_view_matrix(void);
#endif

/* Local Zeebo board boundary: keep dc_program on a game coroutine, yield through
 * nlWaitVSync, and let the applet's one-shot timer supply host frames. */

extern void nlWaitVSync(void);
void nl_tex_frame(void);
void nl_tex_free_all(void);
void nl_obj_free_all(void);

static coro *host_coro;
static coro *game_coro;
static int waits;
static int wait_resumes;
static uintptr_t last_wait_site;
static uint32_t timer_count;
static uint32_t last_game_ms;
static uint32_t last_rd_submit_ms;
static Sint32 (*intr[8])(void);
static int game_main_returned;
static int game_main_return_logged;

static int diag_coord(float value)
{
    if (!(value == value)) return -2147483647;
    if (value > 2147483000.0f) return 2147483647;
    if (value < -2147483000.0f) return -2147483647;
    return (int)value;
}

static unsigned long stage_diag_bits(float v)
{
    union { float f; unsigned long u; } b;
    b.u = 0;
    b.f = v;
    return b.u;
}

static long stage_diag_milli(Float v)
{
    if (!(v == v) || v > 1000000.0f || v < -1000000.0f) return -2147483647L;
    return (long)(v * 1000.0f);
}

static void log_frame_origins(const RD_FRAME *f)
{
    uint32_t origin[3] = { 0, 0, 0 };
    uint32_t format[7] = { 0, 0, 0, 0, 0, 0, 0 };
    uint32_t bad_tex = 0, invalid_state = 0, wide_scene = 0;
    uint32_t scene_z_small = 0, scene_z_reject = 0, scene_z_vertices = 0;
    float scene_min_x = 640.0f, scene_max_x = 0.0f;
    float scene_min_y = 480.0f, scene_max_y = 0.0f;
    int scene_sample = 0;
    long xhist[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    long yhist[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    uint32_t scene_offscreen = 0, scene_vertex_onscreen = 0, scene_degenerate = 0;
    int list, i;
    if (f == NULL) return;
    for (list = 0; list < RD_LISTS; list++) {
        const RD_TRI *tris = f->tris[list];
        for (i = 0; tris != NULL && i < f->ntris[list]; i++) {
            uint16_t st = tris[i].state;
            const RD_STATE *s;
            if (st >= (uint16_t)f->nstates) {
                invalid_state++;
                continue;
            }
            s = &f->states[st];
            if (s->origin < 3) origin[s->origin]++;
            if (s->origin == RD_SCENE) {
                float min_x = tris[i].v[0].x, max_x = min_x;
                float min_y = tris[i].v[0].y, max_y = min_y;
                int v;
                if (scene_sample < 4) {
                    DBGPRINTF("cvs2z-tri: list=%d i=%d st=%d v0=%ld,%ld,%08lx v1=%ld,%ld,%08lx v2=%ld,%ld,%08lx",
                              list, i, (int)st,
                              stage_diag_milli(tris[i].v[0].x), stage_diag_milli(tris[i].v[0].y), stage_diag_bits(tris[i].v[0].z),
                              stage_diag_milli(tris[i].v[1].x), stage_diag_milli(tris[i].v[1].y), stage_diag_bits(tris[i].v[1].z),
                              stage_diag_milli(tris[i].v[2].x), stage_diag_milli(tris[i].v[2].y), stage_diag_bits(tris[i].v[2].z));
                    scene_sample++;
                }
                for (v = 0; v < 3; v++) {
                    float z = tris[i].v[v].z;
                    float vx = tris[i].v[v].x, vy = tris[i].v[v].y;
                    int xb = !(vx >= 0.0f) ? 0 : vx >= 640.0f ? 9 : 1 + (int)(vx / 80.0f);
                    int yb = !(vy >= 0.0f) ? 0 : vy >= 480.0f ? 9 : 1 + (int)(vy / 60.0f);
                    if (xb < 0 || xb > 9) xb = 0;
                    if (yb < 0 || yb > 9) yb = 0;
                    xhist[xb]++;
                    yhist[yb]++;
                    scene_z_vertices++;
                    if (z > 0.0f && z < 0.000244140625f) scene_z_small++;
                    if (!(z >= 1e-30f && z <= 1e30f)) scene_z_reject++;
                    if (!(vx == vx) || !(vy == vy) || vx < -10000.0f || vx > 10000.0f ||
                        vy < -10000.0f || vy > 10000.0f) scene_offscreen++;
                    if (vx >= 0.0f && vx <= 640.0f && vy >= 0.0f && vy <= 480.0f) scene_vertex_onscreen++;
                }
                {
                    float ax = tris[i].v[1].x - tris[i].v[0].x, ay = tris[i].v[1].y - tris[i].v[0].y;
                    float bx = tris[i].v[2].x - tris[i].v[0].x, by = tris[i].v[2].y - tris[i].v[0].y;
                    float ax2 = ax * bx + ay * by;
                    float ay2 = ax * ax + ay * ay, by2 = bx * bx + by * by;
                    if (!(ay2 > 1e-12f) || !(by2 > 1e-12f) ||
                        ax2 * ax2 > 0.999999f * ay2 * by2) scene_degenerate++;
                }
                for (v = 1; v < 3; v++) {
                    float x = tris[i].v[v].x, y = tris[i].v[v].y;
                    if (x < min_x) min_x = x;
                    if (x > max_x) max_x = x;
                    if (y < min_y) min_y = y;
                    if (y > max_y) max_y = y;
                }
                if (min_x < scene_min_x) scene_min_x = min_x;
                if (max_x > scene_max_x) scene_max_x = max_x;
                if (min_y < scene_min_y) scene_min_y = min_y;
                if (max_y > scene_max_y) scene_max_y = max_y;
                if (max_x - min_x > 320.0f && max_y - min_y > 180.0f) wide_scene++;
            }
            if (s->tex != NULL) {
                if (s->tex->texels == NULL || s->tex->format < 0 || s->tex->format >= 7) {
                    bad_tex++;
                } else {
                    format[s->tex->format]++;
                }
            }
        }
    }
    DBGPRINTF("cvs2z-rd: origin scene=%lu front=%lu sprite=%lu fmt=%lu/%lu/%lu/%lu/%lu/%lu/%lu badtex=%lu badstate=%lu bbox=%d,%d-%d,%d wide=%lu zsmall=%lu zreject=%lu/%lu",
              (unsigned long)origin[RD_SCENE], (unsigned long)origin[RD_FRONT],
              (unsigned long)origin[RD_SPRITE], (unsigned long)format[0],
              (unsigned long)format[1], (unsigned long)format[2],
              (unsigned long)format[3], (unsigned long)format[4],
              (unsigned long)format[5], (unsigned long)format[6],
              (unsigned long)bad_tex, (unsigned long)invalid_state,
              diag_coord(scene_min_x), diag_coord(scene_min_y),
              diag_coord(scene_max_x), diag_coord(scene_max_y),
              (unsigned long)wide_scene, (unsigned long)scene_z_small,
              (unsigned long)scene_z_reject,
              (unsigned long)scene_z_vertices);
    DBGPRINTF("cvs2z-hist-x: %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld",
              xhist[0], xhist[1], xhist[2], xhist[3], xhist[4],
              xhist[5], xhist[6], xhist[7], xhist[8], xhist[9]);
    DBGPRINTF("cvs2z-hist-y: %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld onscreen=%lu/%lu far=%lu degen=%lu",
              yhist[0], yhist[1], yhist[2], yhist[3], yhist[4],
              yhist[5], yhist[6], yhist[7], yhist[8], yhist[9],
              (unsigned long)scene_vertex_onscreen,
              (unsigned long)scene_z_vertices,
              (unsigned long)scene_offscreen,
              (unsigned long)scene_degenerate);
}

#ifdef CVS2Z_STAGE_DIAG
static int stage_diag_work_logged;

static void log_stage_state(void)
{
    int side;
    if (Sys == NULL) {
        DBGPRINTF("cvs2z-stage: waits=%d Sys=NULL stage_type=%d", waits, stage_type);
        return;
    }
    DBGPRINTF("cvs2z-stage: waits=%d type=%d stage=%d mode=%d back=%d entry=%d round=%d r=%d/%d/%d attack=%d game=%ld timer=%lu",
              waits, (int)stage_type, (int)Sys->stage, (int)Sys->cs_mode_flag,
              (int)Sys->back_load_flag, (int)Sys->entry_flag, (int)Sys->round,
              (int)Sys->r_no_2, (int)Sys->r_no_3, (int)Sys->r_no_4,
              (int)Sys->first_attack, (long)Sys->game_timer,
              (unsigned long)Sys->stage_timer);
    DBGPRINTF("cvs2z-heads: stage=%d scene=%d effect=%d chains=%d/%d/%d/%d/%d/%d/%d/%d/%d",
              stage_head != NULL ? (int)stage_head->cnt : -1,
              scene_head != NULL ? (int)scene_head->cnt : -1,
              effect_head != NULL ? (int)effect_head->cnt : -1,
              (int)Work_chain_ctr[0], (int)Work_chain_ctr[1], (int)Work_chain_ctr[2],
              (int)Work_chain_ctr[3], (int)Work_chain_ctr[4], (int)Work_chain_ctr[5],
              (int)Work_chain_ctr[6], (int)Work_chain_ctr[7], (int)Work_chain_ctr[8]);
    for (side = 0; side < 2; side++) {
        const PLAYER_WORK *p = &player_work[side];
        DBGPRINTF("cvs2z-player: side=%d be=%d screen=%u pl=%d draw=%ld obj=%d cam=%d xyz=%ld/%ld/%ld posm=%ld/%ld/%ld",
                  side, (int)p->be_flag, (unsigned)p->in_screen, (int)p->pl_type,
                  (long)p->draw_type, (int)p->obj_no, (int)p->cam_no,
                  (long)p->xyz.x.l, (long)p->xyz.y.l, (long)p->xyz.z.l,
                  stage_diag_milli(p->pos.x), stage_diag_milli(p->pos.y),
                  stage_diag_milli(p->pos.z));
    }
    if (Sys->stage_timer > 0 && waits == 4410) {
        const float *view = nl_view_matrix();
        const float *xm = nl_xmtrx();
        float znear = 0.0f, zfar = 0.0f;
        int i;
        memcpy(&znear, nl_objput_param + 0x0c, 4);
        memcpy(&zfar, nl_objput_param + 0x28, 4);
        DBGPRINTF("cvs2z-mtx: waits=%d near=%08lx zfar=%08lx focusX=%08lx focusY=%08lx focus=%08lx pw=%08lx ph=%08lx",
                  waits, stage_diag_bits(znear), stage_diag_bits(zfar),
                  stage_diag_bits(nl_focusX), stage_diag_bits(nl_focusY),
                  stage_diag_bits(nl_focus), stage_diag_bits(nl_projectMatrixWidth),
                  stage_diag_bits(nl_projectMatrixHeight));
        for (i = 0; i < 16; i += 4) {
            DBGPRINTF("cvs2z-mtx-pers[%d]: %08lx %08lx %08lx %08lx", i,
                      stage_diag_bits(nl_cnv_proj_pers[i]),
                      stage_diag_bits(nl_cnv_proj_pers[i + 1]),
                      stage_diag_bits(nl_cnv_proj_pers[i + 2]),
                      stage_diag_bits(nl_cnv_proj_pers[i + 3]));
        }
        for (i = 0; i < 16; i += 4) {
            DBGPRINTF("cvs2z-mtx-view[%d]: %08lx %08lx %08lx %08lx", i,
                      stage_diag_bits(view[i]), stage_diag_bits(view[i + 1]),
                      stage_diag_bits(view[i + 2]), stage_diag_bits(view[i + 3]));
        }
        for (i = 0; i < 16; i += 4) {
            DBGPRINTF("cvs2z-mtx-xm[%d]: %08lx %08lx %08lx %08lx", i,
                      stage_diag_bits(xm[i]), stage_diag_bits(xm[i + 1]),
                      stage_diag_bits(xm[i + 2]), stage_diag_bits(xm[i + 3]));
        }
    }
}

static int stage_diag_head_index(const SCENE_HEAD *head, const void *obj)
{
    int i, limit;
    if (head == NULL || head->obj == NULL || obj == NULL || head->cnt <= 0) return -1;
    limit = head->cnt > 1024 ? 1024 : head->cnt;
    for (i = 0; i < limit; i++) {
        if (head->obj[i] == obj) return i;
    }
    return -1;
}

static void log_stage_work_refs(void)
{
    int list;
    for (list = 5; list <= 7; list++) {
        PLAYER_WORK *w;
        uint32_t index = 0, total = 0, visible = 0;
        uint32_t stage_refs = 0, scene_refs = 0, effect_refs = 0, shown = 0;
        for (w = Work_chain_top[list]; w != NULL && index < 1024; w = w->work_next, index++) {
            int ref = -1, ref_index = -1;
            total++;
            if (w->in_screen) visible++;
            if ((ref_index = stage_diag_head_index(stage_head, w->obj)) >= 0) {
                ref = 1;
                stage_refs++;
            } else if ((ref_index = stage_diag_head_index(effect_head, w->obj)) >= 0) {
                ref = 2;
                effect_refs++;
            } else if ((ref_index = stage_diag_head_index(scene_head, w->obj)) >= 0) {
                ref = 3;
                scene_refs++;
            }
            if (ref == 1 && shown++ < 32) {
                DBGPRINTF("cvs2z-stage-work: list=%d n=%lu id=%d obj_no=%d type=%d screen=%d draw=%08lx obj=%08lx head=%d:%d",
                          list, (unsigned long)index, w->id, w->obj_no, w->type,
                          w->in_screen, (unsigned long)w->draw_type,
                          (unsigned long)w->obj, ref, ref_index);
            }
        }
        DBGPRINTF("cvs2z-stage-work-count: list=%d total=%lu visible=%lu stage=%lu scene=%lu effect=%lu",
                  list, (unsigned long)total, (unsigned long)visible,
                  (unsigned long)stage_refs, (unsigned long)scene_refs,
                  (unsigned long)effect_refs);
    }
}
#endif

/* Temporary symbol-based diagnostics; captured findings are in the run log. */
#if 0
static int find_model_head(const SCENE_HEAD *head, const void *obj)
{
    int i, limit;
    if (head == NULL || head->obj == NULL || obj == NULL || head->cnt <= 0) return -1;
    limit = head->cnt > 1024 ? 1024 : head->cnt;
    for (i = 0; i < limit; i++) {
        if (head->obj[i] == obj) return i;
    }
    return -1;
}

static long uv_diag_q16(float value)
{
    if (value > 32767.0f) return 2147483647L;
    if (value < -32768.0f) return (-2147483647L - 1L);
    return (long)(value * 65536.0f);
}

static void log_scene_uv(const RD_FRAME *f)
{
    float min_u = 32767.0f, max_u = -32768.0f, min_v = 32767.0f, max_v = -32768.0f;
    uint32_t total = 0, clamp_u = 0, clamp_u_out = 0, clamp_v = 0, clamp_v_out = 0;
    uint32_t mode3 = 0, invalid = 0;
    int list, i, v;
    if (f == NULL) return;
    for (list = 0; list < RD_LISTS; list++) {
        const RD_TRI *tris = f->tris[list];
        for (i = 0; tris != NULL && i < f->ntris[list]; i++) {
            uint16_t st = tris[i].state;
            const RD_STATE *s;
            if (st >= (uint16_t)f->nstates) continue;
            s = &f->states[st];
            if (s->origin != RD_SCENE || s->tex == NULL) continue;
            if ((s->uv_mode & 3) == 3) mode3++;
            for (v = 0; v < 3; v++) {
                float u = tris[i].v[v].u, vv = tris[i].v[v].v;
                if (s->uv_mode & 8) u = 1.0f - u;
                if (s->uv_mode & 4) vv = 1.0f - vv;
                total++;
                if (!(u == u) || !(vv == vv) || u > 32767.0f || u < -32768.0f || vv > 32767.0f || vv < -32768.0f) {
                    invalid++;
                    continue;
                }
                if (u < min_u) min_u = u;
                if (u > max_u) max_u = u;
                if (vv < min_v) min_v = vv;
                if (vv > max_v) max_v = vv;
                if (s->uv_mode & 2) { clamp_u++; if (u < 0.0f || u > 1.0f) clamp_u_out++; }
                if (s->uv_mode & 1) { clamp_v++; if (vv < 0.0f || vv > 1.0f) clamp_v_out++; }
            }
        }
    }
    DBGPRINTF("cvs2z-uv: total=%lu mode3tris=%lu u16=%ld..%ld v16=%ld..%ld clampU=%lu/%lu clampV=%lu/%lu invalid=%lu",
              (unsigned long)total, (unsigned long)mode3,
              uv_diag_q16(min_u), uv_diag_q16(max_u), uv_diag_q16(min_v), uv_diag_q16(max_v),
              (unsigned long)clamp_u_out, (unsigned long)clamp_u,
              (unsigned long)clamp_v_out, (unsigned long)clamp_v, (unsigned long)invalid);
}

static void log_scene_uv_samples(const RD_FRAME *f)
{
    uint32_t samples[7] = { 0, 0, 0, 0, 0, 0, 0 };
    uint32_t nonblack[7] = { 0, 0, 0, 0, 0, 0, 0 };
    uint32_t rsum[7] = { 0, 0, 0, 0, 0, 0, 0 };
    uint32_t gsum[7] = { 0, 0, 0, 0, 0, 0, 0 };
    uint32_t bsum[7] = { 0, 0, 0, 0, 0, 0, 0 };
    int list, i, fmt;
    if (f == NULL) return;
    for (list = 0; list < RD_LISTS; list++) {
        const RD_TRI *tris = f->tris[list];
        for (i = 0; tris != NULL && i < f->ntris[list]; i++) {
            uint16_t st = tris[i].state;
            const RD_STATE *s;
            const RD_TEXTURE *t;
            float u, vv;
            int x, y;
            unsigned int idx;
            uint32_t p, c = 0;
            uint8_t r, g, b;
            if (st >= (uint16_t)f->nstates) continue;
            s = &f->states[st];
            t = s->tex;
            if (s->origin != RD_SCENE || t == NULL || t->texels == NULL ||
                t->width < 1 || t->height < 1 || t->format < 0 || t->format >= 7) continue;
            u = (tris[i].v[0].u + tris[i].v[1].u + tris[i].v[2].u) / 3.0f;
            vv = (tris[i].v[0].v + tris[i].v[1].v + tris[i].v[2].v) / 3.0f;
            if (s->uv_mode & 8) u = 1.0f - u;
            if (s->uv_mode & 4) vv = 1.0f - vv;
            if (s->uv_mode & 2) { if (u < 0.0f) u = 0.0f; if (u > 1.0f) u = 1.0f; }
            else { u -= (int)u; if (u < 0.0f) u += 1.0f; }
            if (s->uv_mode & 1) { if (vv < 0.0f) vv = 0.0f; if (vv > 1.0f) vv = 1.0f; }
            else { vv -= (int)vv; if (vv < 0.0f) vv += 1.0f; }
            x = (int)(u * t->width); y = (int)(vv * t->height);
            if (x >= t->width) x = t->width - 1;
            if (y >= t->height) y = t->height - 1;
            idx = (unsigned int)y * (unsigned int)t->width + (unsigned int)x;
            if (t->format == RD_ARGB1555 || t->format == RD_RGB565 || t->format == RD_ARGB4444) {
                const uint8_t *raw = (const uint8_t *)t->texels;
                p = (uint32_t)raw[idx * 2] | ((uint32_t)raw[idx * 2 + 1] << 8);
                if (t->format == RD_ARGB1555) {
                    r = (uint8_t)((p & 31u) * 255u / 31u);
                    g = (uint8_t)(((p >> 5) & 31u) * 255u / 31u);
                    b = (uint8_t)(((p >> 10) & 31u) * 255u / 31u);
                } else if (t->format == RD_RGB565) {
                    r = (uint8_t)((p & 31u) * 255u / 31u);
                    g = (uint8_t)(((p >> 5) & 63u) * 255u / 63u);
                    b = (uint8_t)(((p >> 11) & 31u) * 255u / 31u);
                } else {
                    r = (uint8_t)((p & 15u) * 17u);
                    g = (uint8_t)(((p >> 4) & 15u) * 17u);
                    b = (uint8_t)(((p >> 8) & 15u) * 17u);
                }
            } else {
                const uint8_t *raw = (const uint8_t *)t->texels;
                int pal_idx = t->format == RD_PAL4 ? raw[idx] & 15 : raw[idx];
                c = rd_palette[(s->palette + pal_idx) & 1023];
                r = (uint8_t)(c >> 16); g = (uint8_t)(c >> 8); b = (uint8_t)c;
            }
            fmt = t->format;
            samples[fmt]++;
            if (r > 8 || g > 8 || b > 8) nonblack[fmt]++;
            rsum[fmt] += r; gsum[fmt] += g; bsum[fmt] += b;
        }
    }
    for (fmt = 0; fmt < 7; fmt++) {
        if (samples[fmt] != 0) {
            DBGPRINTF("cvs2z-uvtex: fmt=%d samples=%lu nonblack=%lu avg=%lu/%lu/%lu",
                      fmt, (unsigned long)samples[fmt], (unsigned long)nonblack[fmt],
                      (unsigned long)(rsum[fmt] / samples[fmt]),
                      (unsigned long)(gsum[fmt] / samples[fmt]),
                      (unsigned long)(bsum[fmt] / samples[fmt]));
        }
    }
}

static void log_scene_textures(const RD_FRAME *f)
{
    const RD_TEXTURE *seen_t[32];
    uint16_t seen_palette[32];
    uint8_t seen_alpha[32];
    int seen = 0, si;
    if (f == NULL) return;
    for (si = 0; si < f->nstates && seen < 32; si++) {
        const RD_STATE *s = &f->states[si];
        const RD_TEXTURE *t = s->tex;
        int duplicate = 0, i, sx, sy, samples = 0;
        unsigned long rsum = 0, gsum = 0, bsum = 0, asum = 0;
        if (s->origin != RD_SCENE || t == NULL || t->texels == NULL || t->width < 1 || t->height < 1) continue;
        for (i = 0; i < seen; i++) {
            if (seen_t[i] == t && seen_palette[i] == s->palette && seen_alpha[i] == s->tex_alpha) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate) continue;
        seen_t[seen] = t;
        seen_palette[seen] = s->palette;
        seen_alpha[seen] = s->tex_alpha;
        seen++;
        for (sy = 1; sy <= 4; sy++) {
            int y = sy * t->height / 5;
            if (y >= t->height) y = t->height - 1;
            for (sx = 1; sx <= 4; sx++) {
                int x = sx * t->width / 5;
                unsigned int idx;
                uint32_t c = 0xffffffffu;
                uint8_t r, g, b, a;
                if (x >= t->width) x = t->width - 1;
                idx = (unsigned int)y * (unsigned int)t->width + (unsigned int)x;
                if (t->format == RD_ARGB1555 || t->format == RD_RGB565 || t->format == RD_ARGB4444) {
                    const uint8_t *raw = (const uint8_t *)t->texels;
                    uint32_t p = (uint32_t)raw[idx * 2] | ((uint32_t)raw[idx * 2 + 1] << 8);
                    if (t->format == RD_ARGB1555) {
                        a = (p & 0x8000u) ? 255 : 0;
                        r = (uint8_t)((p & 31u) * 255u / 31u);
                        g = (uint8_t)(((p >> 5) & 31u) * 255u / 31u);
                        b = (uint8_t)(((p >> 10) & 31u) * 255u / 31u);
                    } else if (t->format == RD_RGB565) {
                        a = 255;
                        r = (uint8_t)((p & 31u) * 255u / 31u);
                        g = (uint8_t)(((p >> 5) & 63u) * 255u / 63u);
                        b = (uint8_t)(((p >> 11) & 31u) * 255u / 31u);
                    } else {
                        a = (uint8_t)(((p >> 12) & 15u) * 17u);
                        r = (uint8_t)((p & 15u) * 17u);
                        g = (uint8_t)(((p >> 4) & 15u) * 17u);
                        b = (uint8_t)(((p >> 8) & 15u) * 17u);
                    }
                } else if (t->format == RD_PAL4 || t->format == RD_PAL8) {
                    const uint8_t *raw = (const uint8_t *)t->texels;
                    int pal_idx = t->format == RD_PAL4 ? raw[idx] & 15 : raw[idx];
                    c = rd_palette[(s->palette + pal_idx) & 1023];
                    r = (uint8_t)(c >> 16);
                    g = (uint8_t)(c >> 8);
                    b = (uint8_t)c;
                    a = (uint8_t)(c >> 24);
                } else {
                    r = g = b = a = 255;
                }
                if (!s->tex_alpha) a = 255;
                rsum += r; gsum += g; bsum += b; asum += a; samples++;
            }
        }
        DBGPRINTF("cvs2z-tex: st=%d fmt=%d wh=%dx%d pal=%u serial=%lu alpha=%u shade=%u uv=%u bil=%u avg=%lu/%lu/%lu/%lu",
                  si, t->format, t->width, t->height, (unsigned)s->palette,
                  (unsigned long)t->serial, (unsigned)s->tex_alpha, (unsigned)s->shading,
                  (unsigned)s->uv_mode, (unsigned)s->bilinear,
                  rsum / (unsigned long)samples, gsum / (unsigned long)samples,
                  bsum / (unsigned long)samples, asum / (unsigned long)samples);
    }
}

static void log_game_lists(const RD_FRAME *f)
{
    static int detail_logged;
    uint32_t count[3] = { 0, 0, 0 }, visible[3] = { 0, 0, 0 };
    uint32_t models[3] = { 0, 0, 0 }, bad = 0;
    int list, slot;

    if (Sys == NULL) return;
    for (list = 5; list <= 7; list++) {
        PLAYER_WORK *w;
        uint32_t guard = 0;
        slot = list - 5;
        for (w = Work_chain_top[list]; w != NULL && guard++ < 1024; w = w->work_next) {
            count[slot]++;
            if (w->in_screen) visible[slot]++;
            if (w->obj != NULL) models[slot]++;
        }
        if (guard >= 1024) bad++;
    }
    DBGPRINTF("cvs2z-game: wait=%d mode=%d status=%d stage=%d type=%d back=%d pit=%d r4=%d akebono=%d/%d heads=%ld/%ld/%ld ctr=%d/%d/%d l5=%lu/%lu/%lu l6=%lu/%lu/%lu l7=%lu/%lu/%lu bad=%lu",
              waits, Sys->cs_mode_flag, Sys->game_status, Sys->stage, stage_type,
              Sys->back_load_flag, Sys->pit_off_flag, Sys->r_no_4,
              Sys->akebono_type, Sys->akebono_timer,
              (long)(scene_head != NULL ? scene_head->cnt : -1),
              (long)(stage_head != NULL ? stage_head->cnt : -1),
              (long)(effect_head != NULL ? effect_head->cnt : -1),
              Work_chain_ctr[5], Work_chain_ctr[6], Work_chain_ctr[7],
              (unsigned long)count[0], (unsigned long)visible[0], (unsigned long)models[0],
              (unsigned long)count[1], (unsigned long)visible[1], (unsigned long)models[1],
              (unsigned long)count[2], (unsigned long)visible[2], (unsigned long)models[2],
              (unsigned long)bad);
    if (!detail_logged && count[2] >= 15 && visible[2] >= 10) {
        detail_logged = 1;
        log_scene_uv(f);
        log_scene_uv_samples(f);
        log_scene_textures(f);
        for (list = 5; list <= 7; list += 2) {
            PLAYER_WORK *w;
            uint32_t index = 0;
            for (w = Work_chain_top[list]; w != NULL && index < 1024; w = w->work_next, index++) {
                int ref = -1, ref_idx = -1;
                if ((ref_idx = find_model_head(stage_head, w->obj)) >= 0) ref = 1;
                else if ((ref_idx = find_model_head(effect_head, w->obj)) >= 0) ref = 2;
                else if ((ref_idx = find_model_head(scene_head, w->obj)) >= 0) ref = 3;
                DBGPRINTF("cvs2z-work: list=%d n=%lu id=%d obj_no=%d type=%d type0=%d dir=%d screen=%d prio=%d draw=%08lx obj=%08lx head=%d:%d",
                          list, (unsigned long)index, w->id, w->obj_no, w->type,
                          w->type0, w->dir, w->in_screen, w->obj_prio,
                          (unsigned long)w->draw_type, (unsigned long)w->obj, ref, ref_idx);
            }
        }
    }
}
#endif

void nlInitInterrupt(void)
{
}

Sint32 nlSetIntrFunction(Sint32 no, Sint32 (*fn)(void))
{
    if (no < 0 || no >= 8) {
        return -1;
    }
    intr[no] = fn;
    return 0;
}

/* Synthetic board timer: enough for sys_init.c's vsync_wait() timeout to
 * terminate while the real BREW timer/interrupt layer is not wired yet. */
uint32_t syTmrGetCount(void)
{
    timer_count += 1000;
    return timer_count;
}

uint32_t syTmrDiffCount(uint32_t start, uint32_t end)
{
    return end - start;
}

uint32_t syTmrCountToMicro(uint32_t count)
{
    return count;
}

uint32_t syTmrGenGetCount(void)
{
    return timer_count / 20u;
}

void syTmrGenSetClock(unsigned long clock)
{
    (void)clock;
}

void syTmrGenStart(void)
{
}

static void game_entry(void *arg)
{
    (void)arg;
    dc_program.main();
    game_main_returned = 1;
    for (;;) {
        coro_switch(host_coro);
    }
}

void game_probe_init(void)
{
    host_coro = coro_self();
    game_main_returned = 0;
    game_main_return_logged = 0;
    last_game_ms = 0;
    last_rd_submit_ms = 0;
#ifdef CVS2Z_STAGE_DIAG
    stage_diag_work_logged = 0;
#endif
    game_coro = coro_create(game_entry, NULL, 1u << 20);
}

int game_probe_frame(void)
{
    uint32_t game_start_ms;
    uint32_t rd_start_ms;
    last_game_ms = 0;
    last_rd_submit_ms = 0;
    if (game_coro == NULL) {
        return -1;
    }
    game_start_ms = GETUPTIMEMS();
    nl_tex_frame();
    rd_begin_frame();
    if (waits > 0) {
        if (intr[1] != NULL) {
            intr[1]();
        }
        if (intr[0] != NULL) {
            intr[0]();
        }
    }
    coro_switch(game_coro);
    last_game_ms = GETUPTIMEMS() - game_start_ms;
    if (game_main_returned && !game_main_return_logged) {
        DBGPRINTF("cvs2z-m1: dc_program.main RETURN waits=%d", waits);
        host_stub_report();
        game_main_return_logged = 1;
    }
    rd_start_ms = GETUPTIMEMS();
    cvs2_rd_gles_draw_frame(rd_frame, rd_palette);
    last_rd_submit_ms = GETUPTIMEMS() - rd_start_ms;
    if (waits <= 3 || (waits % 35) == 0) {
        uint32_t sort_calls, sorted_tris, peak_tris;
        DBGPRINTF("cvs2z-m1: board tick waits=%d resumed=%d wait_site=%08lx",
                  waits, wait_resumes, (unsigned long)last_wait_site);
        cvs2_rd_gles_sort_stats(&sort_calls, &sorted_tris, &peak_tris);
        DBGPRINTF("cvs2z-rd: trans sort calls=%lu tris=%lu peak=%lu",
                  (unsigned long)sort_calls, (unsigned long)sorted_tris,
                  (unsigned long)peak_tris);
        DBGPRINTF("cvs2z-rd: lists op=%d punch=%d trans=%d groups=%d states=%d bg=%08lx",
                  rd_frame->ntris[RD_OPAQUE], rd_frame->ntris[RD_PUNCH],
                  rd_frame->ntris[RD_TRANS], rd_frame->ngroups, rd_frame->nstates,
                  (unsigned long)rd_frame->background[0].base);
        if ((waits % 140) == 0) log_frame_origins(rd_frame);
#ifdef CVS2Z_STAGE_DIAG
        if (waits >= 3500 && (waits % 70) == 0) {
            log_stage_state();
            if (!stage_diag_work_logged && Sys != NULL && Sys->stage_timer > 0 &&
                stage_head != NULL && stage_head->cnt > 0) {
                log_stage_work_refs();
                stage_diag_work_logged = 1;
            }
        }
#endif
        host_stub_report();
    }
    return waits;
}

unsigned game_probe_frame_count(void)
{
    return (unsigned)waits;
}

void game_probe_take_timing(uint32_t *game_ms, uint32_t *rd_submit_ms)
{
    if (game_ms != NULL) *game_ms = last_game_ms;
    if (rd_submit_ms != NULL) *rd_submit_ms = last_rd_submit_ms;
    last_game_ms = 0;
    last_rd_submit_ms = 0;
}

void game_probe_shutdown(void)
{
    if (game_coro != NULL) {
        coro_delete(game_coro);
        game_coro = NULL;
    }
    nl_tex_free_all();
    nl_obj_free_all();
    rd_begin_frame();
    rd_background(0xff000000u);
    {
        int i;
        for (i = 0; i < 1024; i++) {
            rd_palette[i] = 0;
        }
    }
    rd_palette_serial = 0;
    host_coro = NULL;
    waits = 0;
    wait_resumes = 0;
    last_game_ms = 0;
    last_rd_submit_ms = 0;
#ifdef CVS2Z_STAGE_DIAG
    stage_diag_work_logged = 0;
#endif
    last_wait_site = 0;
    timer_count = 0;
    intr[0] = intr[1] = NULL;
    game_main_returned = 0;
    game_main_return_logged = 0;
}

void nlWaitVSync(void)
{
    waits++;
    last_wait_site = (uintptr_t)__builtin_return_address(0);
    coro_switch(host_coro);
    wait_resumes++;
}
