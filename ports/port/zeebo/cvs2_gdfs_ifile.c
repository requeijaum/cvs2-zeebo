/* Minimal GDFS ABI compatibility over the local IFile layer.
 *
 * This is the Zeebo equivalent of the Sonic Adventure port's zgdfs.c: the
 * decompiled game still calls these gdFs* entry points, but this file does not
 * implement or link the upstream dc_gd.c/GDFS stack. Every open/read/seek ends
 * in cvs2_ifile_* -> BREW IFileMgr/IFile.
 */

#include "AEEStdLib.h"
#include "cvs2_dc_ifile.h"
#include "cvs2_ifile_brew.h"
#include "shinobi.h"
#include "dc_sdk.h"

#ifndef GDD_ERR_NOTFOUND
#define GDD_ERR_NOTFOUND (-8)
#endif
#ifndef GDD_ERR_NOHNDL
#define GDD_ERR_NOHNDL (-9)
#endif
#ifndef GDD_ERR_ILLHNDL
#define GDD_ERR_ILLHNDL (-10)
#endif
#ifndef GDD_ERR_ILLREQ
#define GDD_ERR_ILLREQ (-32)
#endif
#ifndef GDD_ERR_FATAL
#define GDD_ERR_FATAL (-25)
#endif
#ifndef GDD_STAT_IDLE
#define GDD_STAT_IDLE 0
#endif
#ifndef GDD_STAT_COMPLETE
#define GDD_STAT_COMPLETE 1
#endif
#ifndef GDD_STAT_READ
#define GDD_STAT_READ 2
#endif
#ifndef GDD_STAT_ERR
#define GDD_STAT_ERR 5
#endif
#ifndef GDD_STAT_FATAL
#define GDD_STAT_FATAL 6
#endif
#ifndef GDD_DRVSTAT_PAUSE
#define GDD_DRVSTAT_PAUSE 1
#endif
#ifndef GDD_SCT_SIZE
#define GDD_SCT_SIZE 2048
#endif

#define CVS2_GDFS_HANDLES 8

struct GDS_FS_HANDLE {
    CVS2IFileHandle h;
    Sint32 size;
    Sint32 pos;       /* in 2048-byte sectors */
    Sint32 stat;
    int open;
    int stage_diag;
    char diag_name[16];
};

static struct GDS_FS_HANDLE handles[CVS2_GDFS_HANDLES];
static struct GDS_FS_HANDLE sys_handle;
static Sint32 global_err;
static unsigned int missing_open_seq;

static int is_dc_stage_name(const char *name)
{
    return name != NULL && name[0] == 'D' && name[1] == 'C';
}

static Sint32 total_sectors(Sint32 size)
{
    return (size + GDD_SCT_SIZE - 1) / GDD_SCT_SIZE;
}

static void close_handle(struct GDS_FS_HANDLE *h)
{
    if (h == NULL) {
        return;
    }
    if (h->open) {
        cvs2_ifile_close(&h->h);
        h->open = 0;
    }
    h->size = 0;
    h->pos = 0;
    h->stat = GDD_STAT_IDLE;
    h->stage_diag = 0;
    h->diag_name[0] = 0;
}

GDFS gdFsOpen(const char *fname, void *dirrec)
{
    struct GDS_FS_HANDLE *h = NULL;
    CVS2IFileBrew *fs;
    int i;

    (void)dirrec;
    if (fname == NULL) {
        global_err = GDD_ERR_NOTFOUND;
        return NULL;
    }
    fs = cvs2_dc_ifile_get_fs();
    if (fs == NULL) {
        global_err = GDD_ERR_ILLHNDL;
        return NULL;
    }
    for (i = 0; i < CVS2_GDFS_HANDLES; i++) {
        if (!handles[i].open) {
            h = &handles[i];
            break;
        }
    }
    if (h == NULL) {
        global_err = GDD_ERR_NOHNDL;
        return NULL;
    }
    if (!cvs2_ifile_open(fs, &h->h, fname)) {
        global_err = GDD_ERR_NOTFOUND;
        missing_open_seq++;
        DBGPRINTF("cvs2z-gdfs: open miss seq=%lu file=%s caller=%08lx",
                  (unsigned long)missing_open_seq, fname,
                  (unsigned long)__builtin_return_address(0));
        return NULL;
    }
    h->size = (Sint32)cvs2_ifile_size(&h->h);
    h->pos = 0;
    h->stat = GDD_STAT_IDLE;
    h->open = 1;
    h->stage_diag = is_dc_stage_name(fname);
    h->diag_name[0] = 0;
    if (h->stage_diag) {
        i = 0;
        while (i < (int)sizeof(h->diag_name) - 1 && fname[i] != 0) {
            h->diag_name[i] = fname[i];
            i++;
        }
        h->diag_name[i] = 0;
        DBGPRINTF("cvs2z-gdfs: open stage=%s bytes=%ld sectors=%ld",
                  h->diag_name, (long)h->size, (long)total_sectors(h->size));
    }
    global_err = GDD_ERR_OK;
    return h;
}

Sint32 gdFsGetFileSize(GDFS gd, Sint32 *fsize)
{
    if (gd == NULL || !gd->open || fsize == NULL) {
        return 0;
    }
    *fsize = gd->size;
    return 1;
}

Sint32 gdFsSeek(GDFS gd, Sint32 offset, Sint32 origin)
{
    Sint32 total;
    Sint32 sct;

    if (gd == NULL || !gd->open) {
        return GDD_ERR_ILLHNDL;
    }
    total = total_sectors(gd->size);
    sct = origin == 1 ? gd->pos + offset :
          origin == 2 ? total - offset : offset;
    if (sct < 0 || sct > total) {
        return GDD_ERR_ILLREQ;
    }
    gd->pos = sct;
    return GDD_ERR_OK;
}

Sint32 gdFsRead(GDFS gd, Sint32 nsct, void *buf)
{
    Sint32 offset;
    uint32 want;
    uint32 got;

    if (gd == NULL || !gd->open || buf == NULL || nsct < 0) {
        return GDD_ERR_ILLHNDL;
    }
    offset = gd->pos * GDD_SCT_SIZE;
    if ((Sint32)gd->size <= offset) {
        gd->stat = GDD_STAT_COMPLETE;
        return GDD_ERR_OK;
    }
    want = (uint32)nsct * GDD_SCT_SIZE;
    if (want > (uint32)(gd->size - offset)) {
        want = (uint32)(gd->size - offset);
    }
    if (!cvs2_ifile_seek(&gd->h, (uint32)offset)) {
        gd->stat = GDD_STAT_ERR;
        return GDD_ERR_FATAL;
    }
    got = cvs2_ifile_read(&gd->h, buf, want);
    if (gd->stage_diag) {
        DBGPRINTF("cvs2z-gdfs: read stage=%s pos=%ld nsct=%ld bytes=%lu/%lu",
                  gd->diag_name, (long)gd->pos, (long)nsct,
                  (unsigned long)got, (unsigned long)want);
    }
    if (got < want) {
        gd->stat = GDD_STAT_ERR;
        return GDD_ERR_FATAL;
    }
    gd->pos += (Sint32)((got + GDD_SCT_SIZE - 1) / GDD_SCT_SIZE);
    gd->stat = GDD_STAT_COMPLETE;
    return GDD_ERR_OK;
}

Sint32 gdFsReqRd32(GDFS gd, Sint32 nsct, void *buf)
{
    return gdFsRead(gd, nsct, buf);
}

Sint32 gdFsGetStat(GDFS gd)
{
    if (gd == &sys_handle) {
        return GDD_STAT_COMPLETE;
    }
    if (gd == NULL || !gd->open) {
        return GDD_STAT_FATAL;
    }
    return gd->stat;
}

Sint32 gdFsGetErrStat(GDFS gd)
{
    return (gd == NULL || !gd->open) ? GDD_ERR_ILLHNDL : global_err;
}

void gdFsClose(GDFS gd)
{
    close_handle(gd);
}

Sint32 gdFsInit(Sint32 max_open, void *work, Sint32 max_dirent, void *dirbuf)
{
    int i;
    (void)max_open;
    (void)work;
    (void)max_dirent;
    (void)dirbuf;
    for (i = 0; i < CVS2_GDFS_HANDLES; i++) {
        close_handle(&handles[i]);
    }
    sys_handle.open = 0;
    sys_handle.stat = GDD_STAT_COMPLETE;
    global_err = GDD_ERR_OK;
    return GDD_ERR_OK;
}

void gdFsFinish(void)
{
    int i;
    for (i = 0; i < CVS2_GDFS_HANDLES; i++) {
        close_handle(&handles[i]);
    }
}

GDFS gdFsGetSysHn(void)
{
    return &sys_handle;
}

Sint32 gdFsGetDrvStat(void)
{
    return GDD_DRVSTAT_PAUSE;
}

Sint32 gdFsReqDrvStat(void)
{
    return GDD_ERR_OK;
}

void gdFsEntryErrFuncAll(GDFS_ERRFUNC func, void *obj)
{
    (void)func;
    (void)obj;
}

void gdFsExecServer(void)
{
}

Sint32 gdFsChangeDir(const char *dirname)
{
    (void)dirname;
    return GDD_ERR_OK;
}

Sint32 gdFsGetDirInfo(const char *name, void *dirinfo)
{
    struct GDS_FS_HANDLE *h;
    (void)name;
    (void)dirinfo;
    h = gdFsOpen(name, NULL);
    if (h == NULL) {
        return GDD_ERR_NOTFOUND;
    }
    gdFsClose(h);
    return GDD_ERR_OK;
}
