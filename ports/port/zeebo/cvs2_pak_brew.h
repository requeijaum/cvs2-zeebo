#ifndef CVS2_PAK_BREW_H
#define CVS2_PAK_BREW_H

#include "AEEStdLib.h"
#include "AEEShell.h"
#include "AEEFile.h"

#define CVS2_PAK_INDEX_CAPACITY 0x00020000u

typedef struct {
    IFileMgr *filemgr;
    IFile *file;
    volatile uint8 *index;
    uint32 files;
    uint32 index_sectors;
    uint32 index_bytes;
} CVS2BrewPak;

/* Single-reader adapter for the upstream CVS2DISC.PAK sector/index format. */
boolean cvs2_brew_pak_open(CVS2BrewPak *pak, IShell *shell, const char *path,
                           volatile uint8 *index_buffer, uint32 index_capacity);
boolean cvs2_brew_pak_file(const CVS2BrewPak *pak, const char *name,
                           uint32 *lba, uint32 *bytes);
uint32 cvs2_brew_pak_read(CVS2BrewPak *pak, uint32 lba, uint32 bytes,
                          uint32 offset, void *dest, uint32 want);
void cvs2_brew_pak_close(CVS2BrewPak *pak);

#endif
