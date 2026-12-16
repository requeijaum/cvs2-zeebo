#include "AEEStdErr.h"
#include "cvs2_ifile_brew.h"

enum {
    CVS2_IFILE_READ_CHUNK = 0x00010000
};

boolean cvs2_ifile_init(CVS2IFileBrew *fs, IShell *shell, const char *pack_path,
                        volatile uint8 *index_buffer, uint32 index_capacity)
{
    if (fs == NULL) {
        return FALSE;
    }
    fs->mounted = FALSE;
    if (pack_path != NULL && shell != NULL && index_buffer != NULL) {
        fs->mounted = cvs2_brew_pak_open(&fs->pak, shell, pack_path,
                                         index_buffer, index_capacity);
    }
    return fs->mounted;
}

void cvs2_ifile_shutdown(CVS2IFileBrew *fs)
{
    if (fs == NULL) {
        return;
    }
    cvs2_brew_pak_close(&fs->pak);
    fs->mounted = FALSE;
}

boolean cvs2_ifile_open(CVS2IFileBrew *fs, CVS2IFileHandle *h, const char *name)
{
    FileInfo info;
    uint32 lba, bytes;

    if (fs == NULL || h == NULL || name == NULL) {
        return FALSE;
    }
    h->fs = fs;
    h->loose = NULL;
    h->lba = 0;
    h->size = 0;
    h->pos = 0;
    h->in_pak = FALSE;

    if (fs->mounted && cvs2_brew_pak_file(&fs->pak, name, &lba, &bytes)) {
        h->lba = lba;
        h->size = bytes;
        h->in_pak = TRUE;
        return TRUE;
    }
    if (fs->pak.filemgr == NULL) {
        return FALSE;
    }
    h->loose = IFILEMGR_OpenFile(fs->pak.filemgr, name, _OFM_READ);
    if (h->loose == NULL) {
        return FALSE;
    }
    if (IFILE_GetInfo(h->loose, &info) != SUCCESS) {
        IFILE_Release(h->loose);
        h->loose = NULL;
        return FALSE;
    }
    h->size = info.dwSize;
    return TRUE;
}

uint32 cvs2_ifile_size(const CVS2IFileHandle *h)
{
    return h == NULL ? 0 : h->size;
}

uint32 cvs2_ifile_read(CVS2IFileHandle *h, void *dest, uint32 bytes)
{
    uint32 want;

    if (h == NULL || dest == NULL || h->fs == NULL || h->pos >= h->size || bytes == 0) {
        return 0;
    }
    want = h->size - h->pos;
    if (bytes < want) {
        want = bytes;
    }
    if (h->in_pak) {
        uint32 got = cvs2_brew_pak_read(&h->fs->pak, h->lba, h->size,
                                        h->pos, dest, want);
        h->pos += got;
        return got;
    }
    if (h->loose == NULL ||
        IFILE_Seek(h->loose, _SEEK_START, (int32)h->pos) != SUCCESS) {
        return 0;
    }
    {
        uint32 done = 0;
        while (done < want) {
            uint32 chunk = want - done;
            int got;
            if (chunk > CVS2_IFILE_READ_CHUNK) {
                chunk = CVS2_IFILE_READ_CHUNK;
            }
            got = IFILE_Read(h->loose, (char *)dest + done, chunk);
            if (got <= 0 || (uint32)got > chunk) {
                break;
            }
            done += (uint32)got;
        }
        h->pos += done;
        return done;
    }
}

boolean cvs2_ifile_seek(CVS2IFileHandle *h, uint32 pos)
{
    if (h == NULL || pos > h->size) {
        return FALSE;
    }
    h->pos = pos;
    return TRUE;
}

void cvs2_ifile_close(CVS2IFileHandle *h)
{
    if (h == NULL) {
        return;
    }
    if (h->loose != NULL) {
        IFILE_Release(h->loose);
    }
    h->loose = NULL;
    h->fs = NULL;
    h->size = 0;
    h->pos = 0;
    h->in_pak = FALSE;
}

long cvs2_ifile_read_all(CVS2IFileBrew *fs, const char *name, void *dest, long max)
{
    CVS2IFileHandle h;
    uint32 want;
    uint32 got;

    if (max <= 0 || dest == NULL || !cvs2_ifile_open(fs, &h, name)) {
        return -1;
    }
    want = cvs2_ifile_size(&h);
    if ((uint32)max < want) {
        want = (uint32)max;
    }
    got = cvs2_ifile_read(&h, dest, want);
    cvs2_ifile_close(&h);
    return (long)got;
}
