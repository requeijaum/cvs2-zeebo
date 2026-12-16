#include "cvs2_brew_image.h"
#include "cvs2_pak_brew.h"
#include "naomi_host.h"

static IShell *image_shell;
static volatile uint8 *image_index;
static uint32 image_index_capacity;
static CVS2BrewPak image_pak;
static int image_open;

const char *const dc_pack_name = "CVS2DISC.PAK";
const char *const dc_unpack_mark = ".cvs2_unpacking";
int dc_pack_full;

void cvs2_brew_image_configure(IShell *shell, volatile uint8 *index_buffer, uint32 index_capacity)
{
    if (image_open) {
        cvs2_brew_pak_close(&image_pak);
        image_open = 0;
    }
    image_shell = shell;
    image_index = index_buffer;
    image_index_capacity = index_capacity;
}

int dc_image_mount(const char *disc_path, int chd_ok)
{
    (void)disc_path;
    (void)chd_ok;
    if (image_open) {
        return 1;
    }
    if (image_shell == NULL || image_index == NULL) {
        return 0;
    }
    image_open = cvs2_brew_pak_open(&image_pak, image_shell, dc_pack_name,
                                     image_index, image_index_capacity);
    return image_open;
}

void dc_image_unmount(void)
{
    if (image_open) {
        cvs2_brew_pak_close(&image_pak);
        image_open = 0;
    }
}

int dc_image_mounted(void)
{
    return image_open;
}

int dc_image_chd(void)
{
    return 0;
}

int dc_image_file(const char *name, uint32 *lba, uint32 *bytes)
{
    return image_open && cvs2_brew_pak_file(&image_pak, name, lba, bytes);
}

size_t dc_image_read(uint32 lba, uint32 bytes, uint32 off, void *to, size_t want)
{
    if (!image_open || want > 0xffffffffu) {
        return 0;
    }
    return (size_t)cvs2_brew_pak_read(&image_pak, lba, bytes, off, to, (uint32)want);
}

const char *dc_image_find(const char *disc_path)
{
    (void)disc_path;
    return NULL;
}

const char *dc_image_unpack(const char *disc_path, void (*progress)(uint32 done, uint32 total))
{
    (void)disc_path;
    (void)progress;
    return "BREW reads the PAK in place; unpack is not supported";
}

const char *dc_image_pack(const char *disc_path, void (*progress)(uint32 done, uint32 total))
{
    (void)disc_path;
    (void)progress;
    return "the development PAK is generated on the host";
}

int dc_pack_there(const char *disc_path)
{
    (void)disc_path;
    return image_open;
}

void dc_pack_clear(const char *dir)
{
    (void)dir;
}

void dc_image_drop(void)
{
}
