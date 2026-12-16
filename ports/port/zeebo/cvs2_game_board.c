#include "AEEStdLib.h"
#include "naomi_host.h"
#include "nl.h"
#include "coro.h"
#include "cvs2_ram_brew.h"
#include "../render/rd_list.h"
#include "cvs2_rd_gles.h"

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
static Sint32 (*intr[8])(void);
static int game_main_returned;
static int game_main_return_logged;

static void log_frame_origins(const RD_FRAME *f)
{
    uint32_t origin[3] = { 0, 0, 0 };
    uint32_t format[7] = { 0, 0, 0, 0, 0, 0, 0 };
    uint32_t bad_tex = 0, invalid_state = 0, wide_scene = 0;
    uint32_t scene_z_clip = 0, scene_z_vertices = 0;
    float scene_min_x = 640.0f, scene_max_x = 0.0f;
    float scene_min_y = 480.0f, scene_max_y = 0.0f;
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
                for (v = 0; v < 3; v++) {
                    float z = tris[i].v[v].z;
                    scene_z_vertices++;
                    if (!(z >= -0.000244140625f && z <= 0.000244140625f)) scene_z_clip++;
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
    DBGPRINTF("cvs2z-rd: origin scene=%lu front=%lu sprite=%lu fmt=%lu/%lu/%lu/%lu/%lu/%lu/%lu badtex=%lu badstate=%lu bbox=%d,%d-%d,%d wide=%lu zclip=%lu/%lu",
              (unsigned long)origin[RD_SCENE], (unsigned long)origin[RD_FRONT],
              (unsigned long)origin[RD_SPRITE], (unsigned long)format[0],
              (unsigned long)format[1], (unsigned long)format[2],
              (unsigned long)format[3], (unsigned long)format[4],
              (unsigned long)format[5], (unsigned long)format[6],
              (unsigned long)bad_tex, (unsigned long)invalid_state,
              (int)scene_min_x, (int)scene_min_y, (int)scene_max_x, (int)scene_max_y,
              (unsigned long)wide_scene, (unsigned long)scene_z_clip,
              (unsigned long)scene_z_vertices);
}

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

void syTmrGenSetClock(unsigned int clock)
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
    game_coro = coro_create(game_entry, NULL, 1u << 20);
}

int game_probe_frame(void)
{
    if (game_coro == NULL) {
        return -1;
    }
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
    if (game_main_returned && !game_main_return_logged) {
        DBGPRINTF("cvs2z-m1: dc_program.main RETURN waits=%d", waits);
        host_stub_report();
        game_main_return_logged = 1;
    }
    cvs2_rd_gles_draw_frame(rd_frame, rd_palette);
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
        host_stub_report();
    }
    return waits;
}

unsigned game_probe_frame_count(void)
{
    return (unsigned)waits;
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
