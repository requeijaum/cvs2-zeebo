#ifndef CVS2_ZEEBO_RAM_BREW_PREFIX_H
#define CVS2_ZEEBO_RAM_BREW_PREFIX_H

/* CMake keeps the numeric address for upstream code generation; game C must
 * use the relocatable applet arena when it expands RAM_ADRS/HOST_RAM. */
#include "cvs2_ram_brew.h"
#undef CVS2_RAM_BASE
#define CVS2_RAM_BASE ((unsigned long)cvs2z_game_ram)
#undef HOST_RAM_BASE
#define HOST_RAM_BASE CVS2_RAM_BASE

#endif
