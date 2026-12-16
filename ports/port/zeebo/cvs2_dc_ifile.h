#ifndef CVS2_DC_IFILE_H
#define CVS2_DC_IFILE_H

#include "AEEStdLib.h"
#include "AEEShell.h"
#include "cvs2_ifile_brew.h"

int cvs2_dc_ifile_mount(IShell *shell, const char *pack_path,
                        volatile uint8 *index_buffer, uint32 index_capacity);
void cvs2_dc_ifile_unmount(void);
CVS2IFileBrew *cvs2_dc_ifile_get_fs(void);

#endif
