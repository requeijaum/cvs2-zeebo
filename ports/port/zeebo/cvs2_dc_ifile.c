/* Local IFile-backed replacement for the parts of upstream dc_gd.c that the
 * Dreamcast board needs. The decompiled game's GDFS ABI surface is kept
 * separate; this file implements dc_gd_open/read_file/stop directly over
 * cvs2_ifile_brew, so M0/M1 no longer compile or call GDFS. */

#include "naomi_host.h"
#include "naomi_state.h"
#include "cvs2_dc_ifile.h"
#include "cvs2_ifile_brew.h"

static CVS2IFileBrew dc_ifile;
static int dc_ifile_ready;

int cvs2_dc_ifile_mount(IShell *shell, const char *pack_path,
                        volatile uint8 *index_buffer, uint32 index_capacity)
{
    if (dc_ifile_ready) {
        cvs2_ifile_shutdown(&dc_ifile);
        dc_ifile_ready = 0;
    }
    dc_ifile_ready = cvs2_ifile_init(&dc_ifile, shell, pack_path,
                                      index_buffer, index_capacity);
    return dc_ifile_ready;
}

void cvs2_dc_ifile_unmount(void)
{
    if (dc_ifile_ready) {
        cvs2_ifile_shutdown(&dc_ifile);
        dc_ifile_ready = 0;
    }
}

CVS2IFileBrew *cvs2_dc_ifile_get_fs(void)
{
    return dc_ifile_ready ? &dc_ifile : NULL;
}

int dc_gd_open(const char *disc_path)
{
    (void)disc_path;
    return dc_ifile_ready;
}

void dc_gd_stop(void)
{
    cvs2_dc_ifile_unmount();
}

long dc_gd_read_file(const char *name, void *buf, long max)
{
    if (!dc_ifile_ready) {
        return -1;
    }
    return cvs2_ifile_read_all(&dc_ifile, name, buf, max);
}

/* dc_board.c installs these state hooks; the M0/M1 IFile layer keeps no
 * rollback state yet, so they are explicit no-ops instead of dc_gd.c's. */
void dc_state(STATE_ADD add)
{
    (void)add;
}

void dc_state_loaded(void)
{
}
