#include <assert.h>
#include <stdio.h>

#include "cvs2_frame_input.h"
#include "shinobi.h"

static void expect(const char *script, unsigned frame, unsigned buttons)
{
    uint32_t actual = cvs2_frame_input_buttons(script, frame);
    if (actual != buttons) {
        fprintf(stderr, "frame %u: got 0x%08lx, expected 0x%08lx (%s)\n",
                frame, (unsigned long)actual, (unsigned long)buttons, script);
        assert(actual == buttons);
    }
}

int main(void)
{
    expect("0:start", 0, PDD_DGT_ST);
    expect("0:start", 4, PDD_DGT_ST);
    expect("0:start", 5, 0);
    expect("3:b1,5:up", 2, 0);
    expect("3:b1,5:up", 3, PDD_DGT_TX);
    expect("3:b1,5:up", 4, PDD_DGT_TX);
    expect("3:b1,5:up", 5, PDD_DGT_TX | PDD_DGT_KU);
    expect("3:b1,5:up", 7, PDD_DGT_TX | PDD_DGT_KU);
    expect("3:b1,5:up", 8, PDD_DGT_KU);
    expect("3:b1,5:up", 10, 0);
    expect("bad:up,7:unknown,9:b6", 9, PDD_DGT_TR);
    expect("42949672960:b1,2:down", 2, PDD_DGT_KD);
    expect(NULL, 1, 0);
    puts("frame input script: PASS");
    return 0;
}
