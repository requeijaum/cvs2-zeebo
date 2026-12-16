#include "AEEClassIDs.h"
#include "AEEStdErr.h"
#include "cvs2_pak_brew.h"

enum {
    CVS2_PAK_SECTOR = 2048,
    CVS2_PAK_ENTRY_BYTES = 128,
    CVS2_PAK_HEADER_BYTES = 20,
    CVS2_PAK_MAX_FILES = 65536,
    CVS2_PAK_SEEK_MAX = 0x7fffffff,
    CVS2_PAK_READ_CHUNK = 0x00010000
};

static uint32 pak_le32(const uint8 *p)
{
    return (uint32)p[0] | ((uint32)p[1] << 8) | ((uint32)p[2] << 16) | ((uint32)p[3] << 24);
}

static boolean pak_read_exact(IFile *file, volatile uint8 *dest, uint32 bytes)
{
    uint32 done = 0;
    while (done < bytes) {
        uint32 want = bytes - done;
        int got;
        if (want > CVS2_PAK_READ_CHUNK) {
            want = CVS2_PAK_READ_CHUNK;
        }
        got = IFILE_Read(file, (char *)dest + done, want);
        if (got <= 0 || (uint32)got > want) {
            return FALSE;
        }
        done += (uint32)got;
    }
    return TRUE;
}

static uint8 pak_fold(uint8 c)
{
    return c >= 'A' && c <= 'Z' ? (uint8)(c + ('a' - 'A')) : c;
}

static boolean pak_name_equal(const uint8 *entry_name, const char *name)
{
    uint32 i;
    if (name == NULL) {
        return FALSE;
    }
    for (i = 0; i < 120; i++) {
        uint8 a = entry_name[i];
        uint8 b = (uint8)name[i];
        if (pak_fold(a) != pak_fold(b)) {
            return FALSE;
        }
        if (a == 0) {
            return b == 0;
        }
        if (b == 0) {
            return FALSE;
        }
    }
    return FALSE;
}

void cvs2_brew_pak_close(CVS2BrewPak *pak)
{
    if (pak == NULL) {
        return;
    }
    if (pak->file != NULL) {
        IFILE_Release(pak->file);
    }
    if (pak->filemgr != NULL) {
        IFILEMGR_Release(pak->filemgr);
    }
    pak->file = NULL;
    pak->filemgr = NULL;
    pak->index = NULL;
    pak->files = 0;
    pak->index_sectors = 0;
    pak->index_bytes = 0;
}

boolean cvs2_brew_pak_open(CVS2BrewPak *pak, IShell *shell, const char *path,
                           volatile uint8 *index_buffer, uint32 index_capacity)
{
    static const uint8 magic[12] = { 'C', 'V', 'S', '2', ' ', 'P', 'A', 'C', 'K', ' ', '1', 0 };
    uint8 header[CVS2_PAK_HEADER_BYTES];
    uint32 files, index_sectors, index_bytes, i;
    int result;

    if (pak == NULL || shell == NULL || path == NULL || index_buffer == NULL) {
        return FALSE;
    }
    pak->filemgr = NULL;
    pak->file = NULL;
    pak->index = NULL;
    pak->files = 0;
    pak->index_sectors = 0;
    pak->index_bytes = 0;

    result = ISHELL_CreateInstance(shell, AEECLSID_FILEMGR, (void **)&pak->filemgr);
    if (result != SUCCESS || pak->filemgr == NULL) {
        cvs2_brew_pak_close(pak);
        return FALSE;
    }
    pak->file = IFILEMGR_OpenFile(pak->filemgr, path, _OFM_READ);
    if (pak->file == NULL || IFILE_Seek(pak->file, _SEEK_START, 0) != SUCCESS ||
        !pak_read_exact(pak->file, header, sizeof header)) {
        cvs2_brew_pak_close(pak);
        return FALSE;
    }
    for (i = 0; i < sizeof magic; i++) {
        if (header[i] != magic[i]) {
            cvs2_brew_pak_close(pak);
            return FALSE;
        }
    }
    files = pak_le32(header + 12);
    index_sectors = pak_le32(header + 16);
    if (files == 0 || files > CVS2_PAK_MAX_FILES ||
        files > index_capacity / CVS2_PAK_ENTRY_BYTES || index_sectors == 0) {
        cvs2_brew_pak_close(pak);
        return FALSE;
    }
    index_bytes = files * CVS2_PAK_ENTRY_BYTES;
    if (index_bytes > index_capacity ||
        index_sectors != (index_bytes + CVS2_PAK_SECTOR - 1) / CVS2_PAK_SECTOR ||
        index_sectors > CVS2_PAK_SEEK_MAX / CVS2_PAK_SECTOR ||
        IFILE_Seek(pak->file, _SEEK_START, CVS2_PAK_SECTOR) != SUCCESS ||
        !pak_read_exact(pak->file, index_buffer, index_bytes)) {
        cvs2_brew_pak_close(pak);
        return FALSE;
    }
    for (i = 0; i < files; i++) {
        const uint8 *entry = (const uint8 *)(unsigned long)(index_buffer + i * CVS2_PAK_ENTRY_BYTES);
        uint32 sector = pak_le32(entry + 120);
        uint32 j;
        boolean terminated = FALSE;
        for (j = 0; j < 120; j++) {
            if (entry[j] == 0) {
                terminated = TRUE;
                break;
            }
        }
        if (!terminated || sector < 1 + index_sectors ||
            sector > CVS2_PAK_SEEK_MAX / CVS2_PAK_SECTOR) {
            cvs2_brew_pak_close(pak);
            return FALSE;
        }
    }
    pak->index = index_buffer;
    pak->files = files;
    pak->index_sectors = index_sectors;
    pak->index_bytes = index_bytes;
    return TRUE;
}

boolean cvs2_brew_pak_file(const CVS2BrewPak *pak, const char *name,
                           uint32 *lba, uint32 *bytes)
{
    uint32 i;
    if (pak == NULL || pak->index == NULL || name == NULL || lba == NULL || bytes == NULL) {
        return FALSE;
    }
    for (i = 0; i < pak->files; i++) {
        const uint8 *entry = (const uint8 *)(unsigned long)(pak->index + i * CVS2_PAK_ENTRY_BYTES);
        if (pak_name_equal(entry, name)) {
            uint32 sector = pak_le32(entry + 120);
            *lba = 45000u + sector;
            *bytes = pak_le32(entry + 124);
            return TRUE;
        }
    }
    return FALSE;
}

uint32 cvs2_brew_pak_read(CVS2BrewPak *pak, uint32 lba, uint32 bytes,
                          uint32 offset, void *dest, uint32 want)
{
    uint32 pack_sector, file_offset, done = 0;
    if (pak == NULL || pak->file == NULL || dest == NULL || lba < 45000u || offset >= bytes) {
        return 0;
    }
    if (want > bytes - offset) {
        want = bytes - offset;
    }
    pack_sector = lba - 45000u;
    if (pack_sector > CVS2_PAK_SEEK_MAX / CVS2_PAK_SECTOR ||
        pack_sector * CVS2_PAK_SECTOR > CVS2_PAK_SEEK_MAX - offset) {
        return 0;
    }
    file_offset = pack_sector * CVS2_PAK_SECTOR + offset;
    if (IFILE_Seek(pak->file, _SEEK_START, (int32)file_offset) != SUCCESS) {
        return 0;
    }
    while (done < want) {
        uint32 chunk = want - done;
        int got;
        if (chunk > CVS2_PAK_READ_CHUNK) {
            chunk = CVS2_PAK_READ_CHUNK;
        }
        got = IFILE_Read(pak->file, (char *)dest + done, chunk);
        if (got <= 0 || (uint32)got > chunk) {
            break;
        }
        done += (uint32)got;
    }
    return done;
}
