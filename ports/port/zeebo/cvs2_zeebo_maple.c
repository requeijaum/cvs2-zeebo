#include "shinobi.h"

#define ZEEBO_PAD_SUPPORT (PDD_DGT_TC | PDD_DGT_TB | PDD_DGT_TA | PDD_DGT_ST | \
                           PDD_DGT_KU | PDD_DGT_KD | PDD_DGT_KL | PDD_DGT_KR | \
                           PDD_DGT_TZ | PDD_DGT_TY | PDD_DGT_TX | PDD_DGT_TR | PDD_DGT_TL)

static PDS_PERIPHERALINFO pad_info = {
    .type = PDD_DEVTYPE_CONTROLLER,
    .is_root = 1,
};
static PDS_PERIPHERALINFO none_info;
static PDS_PERIPHERAL pad = {
    .support = ZEEBO_PAD_SUPPORT,
    .name = "Zeebo IHID",
    .info = &pad_info,
};
static PDS_PERIPHERAL none = { .info = &none_info };
static Uint32 pending_buttons;

void cvs2_zeebo_maple_set_buttons(Uint32 buttons)
{
    pending_buttons = buttons & ZEEBO_PAD_SUPPORT;
}

void pdInitPeripheral(Sint32 logic, void *recvbuf, void *sendbuf)
{
    (void)logic;
    (void)recvbuf;
    (void)sendbuf;
    pending_buttons = 0;
    pad.on = 0;
    pad.old = 0;
    pad.press = 0;
    pad.release = 0;
    pad.off = ZEEBO_PAD_SUPPORT;
}

void pdExecPeripheralServer(void)
{
    Uint32 previous = pad.on;
    pad.old = previous;
    pad.on = pending_buttons;
    pad.off = ZEEBO_PAD_SUPPORT & ~pad.on;
    pad.press = pad.on & ~previous;
    pad.release = previous & ~pad.on;
}

PDS_PERIPHERAL *pdGetPeripheral(Uint32 port)
{
    return port == PDD_PORT_A0 ? &pad : &none;
}

PDS_PERIPHERALINFO *pdGetPeripheralInfo(Uint32 port)
{
    return port == PDD_PORT_A0 ? &pad_info : &none_info;
}
