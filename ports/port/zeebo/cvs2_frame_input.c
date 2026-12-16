#include <stddef.h>
#include <stdint.h>

#include "../../../include/shinobi.h"
#include "cvs2_frame_input.h"

static int is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static uint32_t key_bit(const char *name, size_t length)
{
    if (length == 5u && name[0] == 's' && name[1] == 't' && name[2] == 'a' && \
        name[3] == 'r' && name[4] == 't') return PDD_DGT_ST;
    if (length == 2u && name[0] == 'u' && name[1] == 'p') return PDD_DGT_KU;
    if (length == 4u && name[0] == 'd' && name[1] == 'o' && name[2] == 'w' && \
        name[3] == 'n') return PDD_DGT_KD;
    if (length == 4u && name[0] == 'l' && name[1] == 'e' && name[2] == 'f' && \
        name[3] == 't') return PDD_DGT_KL;
    if (length == 5u && name[0] == 'r' && name[1] == 'i' && name[2] == 'g' && \
        name[3] == 'h' && name[4] == 't') return PDD_DGT_KR;
    if (length == 2u && name[0] == 'b' && name[1] == '1') return PDD_DGT_TX;
    if (length == 2u && name[0] == 'b' && name[1] == '2') return PDD_DGT_TY;
    if (length == 2u && name[0] == 'b' && name[1] == '3') return PDD_DGT_TL;
    if (length == 2u && name[0] == 'b' && name[1] == '4') return PDD_DGT_TA;
    if (length == 2u && name[0] == 'b' && name[1] == '5') return PDD_DGT_TB;
    if (length == 2u && name[0] == 'b' && name[1] == '6') return PDD_DGT_TR;
    return 0;
}

uint32_t cvs2_frame_input_buttons(const char *script, uint32_t logical_frame)
{
    const char *p = script;
    uint32_t buttons = 0;
    if (p == NULL) return 0;

    while (*p != '\0') {
        uint32_t at = 0;
        int valid = 1;
        const char *name;
        size_t length;

        if (!is_digit(*p)) {
            valid = 0;
        }
        while (is_digit(*p)) {
            uint32_t digit = (uint32_t)(*p - '0');
            if (at > (UINT32_MAX - digit) / 10u) valid = 0;
            if (valid) at = at * 10u + digit;
            p++;
        }
        if (*p != ':') valid = 0;
        if (*p == ':') p++;
        name = p;
        while ((*p >= 'a' && *p <= 'z') || is_digit(*p)) p++;
        length = (size_t)(p - name);

        if (valid && length != 0 && logical_frame >= at &&
            logical_frame - at < 5u) {
            buttons |= key_bit(name, length);
        }
        while (*p != '\0' && *p != ',') p++;
        if (*p == ',') p++;
    }
    return buttons;
}
