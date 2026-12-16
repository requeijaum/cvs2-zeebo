#include "AEEStdLib.h"
#include "cvs2_dc_ifile.h"
#include "cvs2_ifile_brew.h"
#include "cvs2_ram_brew.h"
#include "naomi_host.h"
#include "naomi_state.h"
#include "dc_sdk.h"

#define DC_PROBE_FILE_SIZE 2387249u
#define DC_PROBE_FNV1A_ATEAM 0xc8013fd9u
#define DC_PROBE_FNV1A_JP 0xce1c76a7u
#define DC_PROBE_PROGRAM_ADDRESS 0x0c010000u

extern Sint32 gdFsSeek(GDFS gd, Sint32 offset, Sint32 origin);
extern void game_probe_init(void);
extern int game_probe_frame(void);
extern unsigned game_probe_frame_count(void);

static int probe_board_started;
static const HOST_PROGRAM probe_program = { 0 };

int host_english;
void (*host_crumb)(const char *what);
void (*state_program)(STATE_ADD add);
void (*state_loaded)(void);
void (*state_settle)(void);

void host_log(const char *fmt, ...)
{
    (void)fmt;
}

unsigned host_frame(void)
{
    return game_probe_frame_count();
}

void dc_pads_state(STATE_ADD add)
{
    (void)add;
}

void dc_vmu_state(STATE_ADD add)
{
    (void)add;
}

void dc_adx_state(STATE_ADD add)
{
    (void)add;
}

void dc_adx_settle(void)
{
}

void ADXT_Finish(void)
{
}

void dc_eng_unmount(void)
{
}

int dc_eng_program(const HOST_PROGRAM *program)
{
    (void)program;
    return 0;
}

int dc_eng_file(const char *name, uint32_t *lba, uint32_t *bytes)
{
    (void)name;
    (void)lba;
    (void)bytes;
    return 0;
}

void board_at_stop(void (*fn)(void))
{
    (void)fn;
}

void board_start(const HOST_PROGRAM *program)
{
    probe_board_started = program == &probe_program;
}

void nlInitInterrupt(void);

static int game_reloc_probe(void)
{
    const HOST_RELOC *r;
    unsigned count = 0;
    int saw_code = 0;

    if (dc_program.main == NULL || dc_program.reloc == NULL) {
        DBGPRINTF("cvs2z-m1: dc_program structure FAIL");
        return 0;
    }
    for (r = dc_program.reloc; r->at != NULL; r++) {
        uintptr_t at = (uintptr_t)r->at;
        uintptr_t to = (uintptr_t)r->to;
        if (at < (uintptr_t)cvs2z_game_ram ||
            at + 4u > (uintptr_t)cvs2z_game_ram + 0x01000000u) {
            DBGPRINTF("cvs2z-m1: dc_program reloc at=%08lx outside arena",
                      (unsigned long)at);
            return 0;
        }
        *(volatile uint32_t *)r->at = (uint32_t)r->to;
        if (at == (uintptr_t)cvs2z_game_ram + 0x1002cu &&
            to == (uintptr_t)cvs2z_game_ram + 0x1f3300u) {
            saw_code = 1;
        }
        count++;
    }
    if (count != 1874u || !saw_code) {
        DBGPRINTF("cvs2z-m1: dc_program reloc FAIL count=%lu saw_code=%d",
                  (unsigned long)count, saw_code);
        return 0;
    }
    DBGPRINTF("cvs2z-m1: dc_program reloc PASS count=%lu main=%08lx",
              (unsigned long)count, (unsigned long)(uintptr_t)dc_program.main);
    return 1;
}

int m0_dc_board_probe(IShell *shell, volatile uint8 *index_buffer)
{
    volatile uint8 *program = (volatile uint8 *)HOST_RAM(DC_PROBE_PROGRAM_ADDRESS);
    uint8 sector_buffer[4096];
    CVS2IFileBrew probe_fs;
    CVS2IFileHandle file;
    uint32 i, hash = 2166136261u;
    int result;

    /* Direct IFile probe first: PAK lookup plus a handle over the BREW IFile. */
    if (!cvs2_ifile_init(&probe_fs, shell, "CVS2DISC.PAK", index_buffer,
                         CVS2_PAK_INDEX_CAPACITY)) {
        DBGPRINTF("cvs2z-m1: IFile PAK mount failed");
        return 0;
    }
    if (!cvs2_ifile_open(&probe_fs, &file, "1ST_READ.BIN")) {
        DBGPRINTF("cvs2z-m1: IFile open 1ST_READ.BIN failed");
        cvs2_ifile_shutdown(&probe_fs);
        return 0;
    }
    if (cvs2_ifile_size(&file) != DC_PROBE_FILE_SIZE ||
        cvs2_ifile_read(&file, sector_buffer, sizeof sector_buffer) != sizeof sector_buffer ||
        !cvs2_ifile_seek(&file, 0) ||
        cvs2_ifile_read(&file, sector_buffer, sizeof sector_buffer) != sizeof sector_buffer) {
        DBGPRINTF("cvs2z-m1: IFile read/seek failed size=%lu",
                  (unsigned long)cvs2_ifile_size(&file));
        cvs2_ifile_close(&file);
        cvs2_ifile_shutdown(&probe_fs);
        return 0;
    }
    cvs2_ifile_close(&file);
    cvs2_ifile_shutdown(&probe_fs);

    /* dc_board.c is unchanged; local cvs2_dc_ifile supplies dc_gd_* over IFile. */
    if (!cvs2_dc_ifile_mount(shell, "CVS2DISC.PAK", index_buffer,
                             CVS2_PAK_INDEX_CAPACITY)) {
        DBGPRINTF("cvs2z-m1: board IFile mount failed");
        return 0;
    }
    probe_board_started = 0;
    result = dc_init(&probe_program, "CVS2DISC.PAK");
    if (!result || !probe_board_started) {
        DBGPRINTF("cvs2z-m1: dc_board.c dc_init failed result=%d board_start=%d",
                  result, probe_board_started);
        dc_gd_stop();
        return 0;
    }
    for (i = 0; i < DC_PROBE_FILE_SIZE; i++) {
        hash = (hash ^ program[i]) * 16777619u;
    }
    if (hash != DC_PROBE_FNV1A_ATEAM && hash != DC_PROBE_FNV1A_JP) {
        DBGPRINTF("cvs2z-m1: program hash mismatch fnv=%08lx jp=%08lx ateam=%08lx",
                  (unsigned long)hash, (unsigned long)DC_PROBE_FNV1A_JP,
                  (unsigned long)DC_PROBE_FNV1A_ATEAM);
        dc_gd_stop();
        return 0;
    }
    for (i = 0; i < sizeof sector_buffer; i++) {
        if (sector_buffer[i] != program[i]) {
            DBGPRINTF("cvs2z-m1: IFile sector compare failed at %lu",
                      (unsigned long)i);
            dc_gd_stop();
            return 0;
        }
    }
    /* Compatibility ABI only: the decompiled game still calls gdFs*;
     * cvs2_gdfs_ifile.c implements it over the same IFile layer. */
    {
        GDFS gd = NULL;
        Sint32 gd_size = 0;
        if (gdFsInit(8, NULL, 0, NULL) != GDD_ERR_OK ||
            (gd = gdFsOpen("1ST_READ.BIN", NULL)) == NULL ||
            !gdFsGetFileSize(gd, &gd_size) ||
            gd_size != (Sint32)DC_PROBE_FILE_SIZE ||
            gdFsSeek(gd, 0, 0) != GDD_ERR_OK ||
            gdFsRead(gd, 2, sector_buffer) != GDD_ERR_OK) {
            DBGPRINTF("cvs2z-m1: GDFS ABI shim over IFile FAIL");
            if (gd != NULL) {
                gdFsClose(gd);
            }
            dc_gd_stop();
            return 0;
        }
        for (i = 0; i < sizeof sector_buffer; i++) {
            if (sector_buffer[i] != program[i]) {
                DBGPRINTF("cvs2z-m1: GDFS ABI shim compare failed at %lu",
                          (unsigned long)i);
                gdFsClose(gd);
                dc_gd_stop();
                return 0;
            }
        }
        gdFsClose(gd);
    }
    if (!game_reloc_probe()) {
        dc_gd_stop();
        return 0;
    }
    DBGPRINTF("cvs2z-m1: dc_program main ENTER");
    game_probe_init();
    DBGPRINTF("cvs2z-m1: game coroutine armed for applet timer");
    DBGPRINTF("cvs2z-m1: dc_board.c dc_init PASS bytes=%lu fnv=%08lx",
              (unsigned long)DC_PROBE_FILE_SIZE, (unsigned long)hash);
    DBGPRINTF("cvs2z-m1: IFile PAK PASS file=%lu bytes, read/seek verified",
              (unsigned long)DC_PROBE_FILE_SIZE);
    DBGPRINTF("cvs2z-m1: GDFS ABI shim PASS over IFile");
    DBGPRINTF("cvs2z-m1: dc_program reloc PASS");
    return 1;
}
