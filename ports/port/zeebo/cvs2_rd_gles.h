#ifndef CVS2_RD_GLES_H
#define CVS2_RD_GLES_H

#include "rd_list.h"

/* Decode the frame's RGBA5551/565/4444 and palette textures for GLES 1.0-CM. */
void cvs2_rd_gles_draw_frame(const RD_FRAME *f, const uint32_t *palette);
void cvs2_rd_gles_reset(void);
void cvs2_rd_gles_sort_stats(uint32_t *sort_calls, uint32_t *sorted_tris, uint32_t *peak_tris);

#endif
