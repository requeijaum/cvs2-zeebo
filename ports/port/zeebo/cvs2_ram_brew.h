#ifndef CVS2_RAM_BREW_H
#define CVS2_RAM_BREW_H

/* BREW links the main-RAM arena into module BSS, so its runtime address is relocatable. */
extern unsigned char cvs2z_game_ram[];
#ifndef CVS2_RAM_BASE
#define CVS2_RAM_BASE ((unsigned long)cvs2z_game_ram)
#endif
#ifndef CVS2_RAM_SIZE
#define CVS2_RAM_SIZE 0x01000000u
#endif

#endif
