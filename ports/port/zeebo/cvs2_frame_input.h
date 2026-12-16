#ifndef CVS2_FRAME_INPUT_H
#define CVS2_FRAME_INPUT_H

#include <stdint.h>

/* Linux CVS2_PRESS semantics: each p1 key holds for five zero-based game frames. */
uint32_t cvs2_frame_input_buttons(const char *script, uint32_t logical_frame);

#endif
