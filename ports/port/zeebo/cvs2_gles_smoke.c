#include "GLES_1x.h"
#include "gles/gl.h"
#include "cvs2_gles_smoke.h"
#include "cvs2_rd_gles.h"
#include "rd_list.h"

/* M1 renderer smoke test through RD_FRAME/RD_TRI and the Zeebo GLES backend:
 * two opaque textured quads plus an ARGB4444 inset.
 * Left: 2x2 ARGB1555 red/green over blue/white.
 * Right: 2x2 PAL4 yellow/cyan over magenta/black.
 * Center: 2x2 ARGB4444 red/green/blue/white. */

static RD_FRAME smoke_frame;
static RD_TEXTURE smoke_tex;
static RD_TEXTURE smoke_tex_pal;
static RD_TEXTURE smoke_tex_4444;
static uint32_t smoke_palette[1024];
static const uint8_t smoke_texels[8] = {
    0x00, 0xFC, 0xE0, 0x83,
    0x1F, 0x80, 0xFF, 0xFF
};
static const uint8_t smoke_pal_texels[4] = { 0, 1, 2, 3 };
static const uint8_t smoke_4444_texels[8] = {
    0x00, 0xFF, 0xF0, 0xF0,
    0x0F, 0xF0, 0xFF, 0xFF
};

static void fill_vtx(RD_VTX *v, float x, float y, float u, float vv, uint32_t argb)
{
    v->x = x;
    v->y = y;
    v->z = 1.0f;
    v->u = u;
    v->v = vv;
    v->base = argb;
    v->offset = 0;
}

void cvs2_gles_smoke_draw(void)
{
    RD_STATE *s0 = &smoke_frame.states[0];
    RD_STATE *s1 = &smoke_frame.states[1];
    RD_STATE *s2 = &smoke_frame.states[2];
    RD_TRI *t = smoke_frame.pool;

    smoke_tex.width = 2;
    smoke_tex.height = 2;
    smoke_tex.format = RD_ARGB1555;
    smoke_tex.texels = (void *)smoke_texels;
    smoke_tex.serial = 1;
    smoke_tex.levels = 0;

    smoke_palette[0] = 0xFFFFFF00u;
    smoke_palette[1] = 0xFF00FFFFu;
    smoke_palette[2] = 0xFFFF00FFu;
    smoke_palette[3] = 0xFF000000u;
    smoke_tex_pal.width = 2;
    smoke_tex_pal.height = 2;
    smoke_tex_pal.format = RD_PAL4;
    smoke_tex_pal.texels = (void *)smoke_pal_texels;
    smoke_tex_pal.serial = 1;
    smoke_tex_pal.levels = 0;
    smoke_tex_4444.width = 2;
    smoke_tex_4444.height = 2;
    smoke_tex_4444.format = RD_ARGB4444;
    smoke_tex_4444.texels = (void *)smoke_4444_texels;
    smoke_tex_4444.serial = 1;
    smoke_tex_4444.levels = 0;

    s0->list = RD_OPAQUE;
    s0->depth = RD_ALWAYS;
    s0->zwrite = 0;
    s0->src = RD_ONE;
    s0->dst = RD_ZERO;
    s0->shading = RD_MODULATE;
    s0->use_alpha = 1;
    s0->tex_alpha = 1;
    s0->bilinear = 0;
    s0->fog = RD_FOG_NONE;
    s0->uv_mode = 0;
    s0->cull = 0;
    s0->tex = &smoke_tex;
    s0->palette = 0;
    *s1 = *s0;
    s1->tex = &smoke_tex_pal;
    *s2 = *s0;
    s2->shading = RD_DECAL;
    s2->tex = &smoke_tex_4444;

    smoke_frame.nstates = 3;
    smoke_frame.tris[RD_OPAQUE] = smoke_frame.pool;
    smoke_frame.ntris[RD_OPAQUE] = 6;
    smoke_frame.room[RD_OPAQUE] = RD_POOL_TRIS;

    t[0].state = 0;
    fill_vtx(&t[0].v[0], 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFFFFu);
    fill_vtx(&t[0].v[1], 0.0f, 480.0f, 0.0f, 1.0f, 0xFFFFFFFFu);
    fill_vtx(&t[0].v[2], 320.0f, 480.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
    t[1].state = 0;
    fill_vtx(&t[1].v[0], 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFFFFu);
    fill_vtx(&t[1].v[1], 320.0f, 480.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
    fill_vtx(&t[1].v[2], 320.0f, 0.0f, 1.0f, 0.0f, 0xFFFFFFFFu);

    t[2].state = 1;
    fill_vtx(&t[2].v[0], 320.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFFFFu);
    fill_vtx(&t[2].v[1], 320.0f, 480.0f, 0.0f, 1.0f, 0xFFFFFFFFu);
    fill_vtx(&t[2].v[2], 640.0f, 480.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
    t[3].state = 1;
    fill_vtx(&t[3].v[0], 320.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFFFFu);
    fill_vtx(&t[3].v[1], 640.0f, 480.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
    fill_vtx(&t[3].v[2], 640.0f, 0.0f, 1.0f, 0.0f, 0xFFFFFFFFu);

    t[4].state = 2;
    fill_vtx(&t[4].v[0], 256.0f, 176.0f, 0.0f, 0.0f, 0xFFFFFFFFu);
    fill_vtx(&t[4].v[1], 256.0f, 304.0f, 0.0f, 1.0f, 0xFFFFFFFFu);
    fill_vtx(&t[4].v[2], 384.0f, 304.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
    t[5].state = 2;
    fill_vtx(&t[5].v[0], 256.0f, 176.0f, 0.0f, 0.0f, 0xFFFFFFFFu);
    fill_vtx(&t[5].v[1], 384.0f, 304.0f, 1.0f, 1.0f, 0xFFFFFFFFu);
    fill_vtx(&t[5].v[2], 384.0f, 176.0f, 1.0f, 0.0f, 0xFFFFFFFFu);

    cvs2_rd_gles_draw_frame(&smoke_frame, smoke_palette);
}
