#ifndef CVS2_IFILE_BREW_H
#define CVS2_IFILE_BREW_H

#include "AEEStdLib.h"
#include "AEEShell.h"
#include "AEEFile.h"
#include "cvs2_pak_brew.h"

/* Direct BREW IFileMgr/IFile storage layer for the Zeebo front.
 * No GDFS API is involved here: the PAK index is only a lookup table and
 * every byte read goes through an IFile handle. */

typedef struct {
    CVS2BrewPak pak;
    boolean mounted;
} CVS2IFileBrew;

typedef struct {
    CVS2IFileBrew *fs;
    IFile *loose;
    uint32 lba;
    uint32 size;
    uint32 pos;
    boolean in_pak;
} CVS2IFileHandle;

boolean cvs2_ifile_init(CVS2IFileBrew *fs, IShell *shell, const char *pack_path,
                        volatile uint8 *index_buffer, uint32 index_capacity);
void cvs2_ifile_shutdown(CVS2IFileBrew *fs);
boolean cvs2_ifile_open(CVS2IFileBrew *fs, CVS2IFileHandle *h, const char *name);
uint32 cvs2_ifile_size(const CVS2IFileHandle *h);
uint32 cvs2_ifile_read(CVS2IFileHandle *h, void *dest, uint32 bytes);
boolean cvs2_ifile_seek(CVS2IFileHandle *h, uint32 pos);
void cvs2_ifile_close(CVS2IFileHandle *h);
long cvs2_ifile_read_all(CVS2IFileBrew *fs, const char *name, void *dest, long max);

#endif
