/* CvS2 Zeebo M0: official BREW applet, GLES1 surface, timer-driven M1 game loop. */

#include "AEEAppGen.h"
#include "AEEBitmap.h"
#include "AEEStdLib.h"
#include "AEEStdErr.h"
#include "AEEFile.h"
#include "AEEDisp.h"
#include "AEEClassIDs.h"
#include "AEEHID.bid"
#include "AEEIHID.h"
#include "AEEIHIDDevice.h"
#include "AEEHIDDevice_Joystick.h"
#include "EGL_1x.h"
#include "GLES_1x.h"
#include "gles/egl.h"
#include "gles/gl.h"

#include "cvs2z_m0.bid"
#ifdef CVS2Z_AUDIO_PROBE
#include "cvs2z_audio.bid"
#include "AEEMedia.h"
#include "AEEMediaUtil.h"
#ifdef CVS2Z_AUDIO_PROBE_PAK
#include "cvs2_pak_brew.h"
#endif
#endif
#ifdef CVS2Z_M0_MEM16
#include "cvs2_ram_brew.h"
#include "cvs2_pak_brew.h"
#include "../include/port_prefix.h"
#include "../include/naomi_host.h"
#include "../include/naomi_input.h"
#include "../../../include/shinobi.h"
#include "../../../include/system.h"
#ifdef CVS2Z_PRESS_SCRIPT
#include "cvs2_frame_input.h"
#endif
#endif
#ifdef CVS2Z_GLES_SMOKE
#include "cvs2_gles_smoke.h"
#endif

enum { M0_FRAME_MS = 28, M0_REPORT_FRAMES = 35, M0_PACING_REPORT_TICKS = 70 };

#ifdef CVS2Z_M0_MEM16
/* Optional M1 memory spike: one contiguous Dreamcast-sized arena in module BSS. */
uint8 cvs2z_game_ram[0x01000000] __attribute__((aligned(0x10000), used));
/* This table must not live in the Dreamcast arena: game loads reuse 0x0C800000. */
static volatile uint8 m0_pak_index[CVS2_PAK_INDEX_CAPACITY];
#endif

typedef struct M0App {
    AEEApplet app;                 /* BREW requires this first */
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    uint32 width;
    uint32 height;
    uint32 frames;
    uint32 key_seen;
    uint32 hid_events;
    uint32 hid_buttons;
    uint32 pacing_window_start_ms;
    uint32 pacing_window_timers;
    uint32 pacing_window_swaps;
    uint32 pacing_window_work_ms;
    uint32 pacing_window_game_ms;
    uint32 pacing_window_rd_submit_ms;
    uint32 pacing_window_swap_ms;
    IHID *hid;
    IHIDDevice *joystick;
    boolean hid_poll_error_logged;
    boolean sdk_ready;
    boolean gl_ready;
    boolean color_flip;
    boolean game_ready;
#ifdef CVS2Z_PRESS_SCRIPT
    uint32 script_buttons;
    boolean script_state_logged;
#endif
#ifdef CVS2Z_AUDIO_PROBE
    IMedia *media;
#endif
} M0App;

static boolean m0_handle_event(IApplet *pi, AEEEvent event, uint16 wparam,
                               uint32 dparam);
static void m0_timer(IApplet *pi);
static boolean m0_open_gl(M0App *me);
static void m0_close_gl(M0App *me);
static void m0_hid_open(M0App *me);
static void m0_hid_close(M0App *me);
static void m0_hid_poll(M0App *me);
static boolean m0_probe_dc_board(M0App *me);
static void m0_stop_dc_board(M0App *me);
#ifdef CVS2Z_M0_MEM16
int m0_dc_board_probe(IShell *shell, volatile uint8 *index_buffer);
int game_probe_frame(void);
unsigned game_probe_frame_count(void);
void game_probe_take_timing(uint32 *game_ms, uint32 *rd_submit_ms);
void game_probe_shutdown(void);
void dc_gd_stop(void);
void cvs2_zeebo_maple_set_buttons(uint32 buttons);
void cvs2_rd_gles_reset(void);
#endif

static void m0_schedule(M0App *me, uint32 delay_ms)
{
    ISHELL_SetTimer(me->app.m_pIShell, delay_ms != 0 ? delay_ms : 1,
                    (PFNNOTIFY)m0_timer, (void *)me);
}

/* BREW timers are one-shot: subtract callback work so 28 ms is start-to-start. */
static uint32 m0_next_delay(uint32 callback_start_ms)
{
    uint32 used_ms = GETUPTIMEMS() - callback_start_ms;
    return used_ms >= M0_FRAME_MS ? 1u : M0_FRAME_MS - used_ms;
}

static void m0_pacing_report(M0App *me, uint32 callback_start_ms,
                             boolean swapped, uint32 work_ms, uint32 swap_ms)
{
    uint32 intervals;
    uint32 elapsed_ms;
    uint32 avg_period_us;

    if (me->pacing_window_timers == 0) {
        me->pacing_window_start_ms = callback_start_ms;
    }
    me->pacing_window_timers++;
    if (swapped) me->pacing_window_swaps++;
    me->pacing_window_work_ms += work_ms;
    me->pacing_window_swap_ms += swap_ms;
    if (me->pacing_window_timers < M0_PACING_REPORT_TICKS) return;

    elapsed_ms = callback_start_ms - me->pacing_window_start_ms;
    intervals = me->pacing_window_timers - 1u;
    avg_period_us = intervals != 0 ? elapsed_ms * 1000u / intervals : 0u;
#ifdef CVS2Z_M0_MEM16
    DBGPRINTF("cvs2z-pacing: timers=%lu swaps=%lu game_waits=%lu elapsed_ms=%lu avg_period_us=%lu work_ms=%lu game_ms=%lu rd_submit_ms=%lu swap_ms=%lu target_us=%u",
              (unsigned long)me->pacing_window_timers,
              (unsigned long)me->pacing_window_swaps,
              (unsigned long)game_probe_frame_count(),
              (unsigned long)elapsed_ms,
              (unsigned long)avg_period_us,
              (unsigned long)me->pacing_window_work_ms,
              (unsigned long)me->pacing_window_game_ms,
              (unsigned long)me->pacing_window_rd_submit_ms,
              (unsigned long)me->pacing_window_swap_ms,
              (unsigned)(M0_FRAME_MS * 1000u));
#else
    DBGPRINTF("cvs2z-pacing: timers=%lu swaps=%lu elapsed_ms=%lu avg_period_us=%lu work_ms=%lu swap_ms=%lu target_us=%u",
              (unsigned long)me->pacing_window_timers,
              (unsigned long)me->pacing_window_swaps,
              (unsigned long)elapsed_ms,
              (unsigned long)avg_period_us,
              (unsigned long)me->pacing_window_work_ms,
              (unsigned long)me->pacing_window_swap_ms,
              (unsigned)(M0_FRAME_MS * 1000u));
#endif
    me->pacing_window_timers = 0;
    me->pacing_window_swaps = 0;
    me->pacing_window_work_ms = 0;
    me->pacing_window_game_ms = 0;
    me->pacing_window_rd_submit_ms = 0;
    me->pacing_window_swap_ms = 0;
}

static void m0_log_heap(const char *where)
{
    uint32 total = 0;
    uint32 largest = 0;
    uint32 free_bytes = GETRAMFREE(&total, &largest);
    DBGPRINTF("cvs2z-m0: heap %s free=%lu total=%lu largest=%lu",
              where, (unsigned long)free_bytes, (unsigned long)total,
              (unsigned long)largest);
}

#ifdef CVS2Z_M0_MEM16
#define M0_SH4_RAM_BASE 0x0c000000u
#define M0_SH4_RAM_SIZE 0x01000000u

/* Bounds-checked wrapper around the upstream HOST_RAM macro in the mem16 probe. */
static volatile uint8 *m0_map_sh4(uint32 address)
{
    if (address < M0_SH4_RAM_BASE || address - M0_SH4_RAM_BASE >= M0_SH4_RAM_SIZE) {
        return NULL;
    }
    return (volatile uint8 *)HOST_RAM(address);
}

typedef struct {
    char *at;
    char *to;
} M0HostReloc;

static const char m0_reloc_payload[] = "RAM-RELOC-PASS";
static const M0HostReloc m0_reloc_probe[] = {
    { (char *)(unsigned long)(M0_SH4_RAM_BASE + 0x10100), (char *)m0_reloc_payload },
    { NULL, NULL }
};

static boolean m0_apply_reloc_probe(void)
{
    const M0HostReloc *reloc;
    volatile uint32 *slot;
    const char *target;
    const char *a;
    const char *b;

    for (reloc = m0_reloc_probe; reloc->at != NULL; reloc++) {
        slot = (volatile uint32 *)m0_map_sh4((uint32)(unsigned long)reloc->at);
        if (slot == NULL) {
            return FALSE;
        }
        *slot = (uint32)(unsigned long)reloc->to;
    }
    slot = (volatile uint32 *)m0_map_sh4(M0_SH4_RAM_BASE + 0x10100);
    if (slot == NULL) {
        return FALSE;
    }
    target = (const char *)(unsigned long)*slot;
    if (target != m0_reloc_payload) {
        return FALSE;
    }
    a = target;
    b = m0_reloc_payload;
    while (*a != 0 && *b != 0 && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

extern uint8 cvs2z_defsym_probe[];
static const char m0_symbolic_reloc_payload[] = "SYMBOLIC-HOST-RELOC-PASS";
static const HOST_RELOC m0_symbolic_reloc_probe[] = {
    { (char *)(cvs2z_game_ram + 0x10200), (char *)m0_symbolic_reloc_payload },
    { NULL, NULL }
};

static boolean m0_apply_symbolic_reloc_probe(void)
{
    const HOST_RELOC *reloc;
    volatile uint32 *slot;
    const char *target;
    const char *a;
    const char *b;

    for (reloc = m0_symbolic_reloc_probe; reloc->at != NULL; reloc++) {
        slot = (volatile uint32 *)reloc->at;
        *slot = (uint32)(uintptr_t)reloc->to;
    }
    slot = (volatile uint32 *)&cvs2z_game_ram[0x10200];
    target = (const char *)(uintptr_t)*slot;
    if (target != m0_symbolic_reloc_payload ||
        (uintptr_t)cvs2z_defsym_probe != (uintptr_t)&cvs2z_game_ram[0x20000]) {
        return FALSE;
    }
    a = target;
    b = m0_symbolic_reloc_payload;
    while (*a != 0 && *b != 0 && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
#endif

static void m0_probe_game_ram(void)
{
#ifdef CVS2Z_M0_MEM16
    volatile uint8 *first = m0_map_sh4(M0_SH4_RAM_BASE);
    volatile uint8 *program = m0_map_sh4(M0_SH4_RAM_BASE + 0x10000);
    volatile uint8 *last = m0_map_sh4(M0_SH4_RAM_BASE + M0_SH4_RAM_SIZE - 1);
    boolean bounds_ok = m0_map_sh4(M0_SH4_RAM_BASE - 1) == NULL &&
                        m0_map_sh4(M0_SH4_RAM_BASE + M0_SH4_RAM_SIZE) == NULL;
    boolean ram_adrs_ok = (uintptr_t)RAM_ADRS(M0_SH4_RAM_BASE) == (uintptr_t)&cvs2z_game_ram[0] &&
                          (uintptr_t)RAM_ADRS(M0_SH4_RAM_BASE + 0x10000) ==
                              (uintptr_t)&cvs2z_game_ram[0x10000] &&
                          (uintptr_t)RAM_ADRS(M0_SH4_RAM_BASE + M0_SH4_RAM_SIZE - 1) ==
                              (uintptr_t)&cvs2z_game_ram[M0_SH4_RAM_SIZE - 1];
    if (first == NULL || program == NULL || last == NULL || !bounds_ok || !ram_adrs_ok ||
        first != &cvs2z_game_ram[0] || program != &cvs2z_game_ram[0x10000] ||
        last != &cvs2z_game_ram[M0_SH4_RAM_SIZE - 1]) {
        DBGPRINTF("cvs2z-m0: SH4 RAM map FAIL bounds=%d RAM_ADRS=%d", bounds_ok, ram_adrs_ok);
        return;
    }
    *first = 0x5a;
    *program = 0x69;
    *last = 0xa5;
    if (!m0_apply_reloc_probe()) {
        DBGPRINTF("cvs2z-m0: host_reloc-style pointer check FAIL");
        return;
    }
    if (!m0_apply_symbolic_reloc_probe()) {
        DBGPRINTF("cvs2z-m0: symbolic HOST_RELOC/--defsym check FAIL");
        return;
    }
    DBGPRINTF("cvs2z-m0: HOST_RAM/RAM_ADRS + numeric/symbolic relocation PASS: "
              "base->+0, program->+0x10000, end->+0xffffff; sentinels=%x/%x/%x",
              (unsigned)*first, (unsigned)*program, (unsigned)*last);
#else
    DBGPRINTF("cvs2z-m0: no game-RAM arena in this build");
#endif
}

static boolean m0_probe_dc_board(M0App *me)
{
#ifdef CVS2Z_M0_MEM16
    if (!m0_dc_board_probe(me->app.m_pIShell, m0_pak_index)) {
        DBGPRINTF("cvs2z-m0: dc_board.c probe failed or skipped");
        return FALSE;
    }
    return TRUE;
#else
    (void)me;
    return FALSE;
#endif
}

static void m0_stop_dc_board(M0App *me)
{
#ifdef CVS2Z_M0_MEM16
    if (me->game_ready) {
        game_probe_shutdown();
        dc_gd_stop();
        me->game_ready = FALSE;
    }
#else
    (void)me;
#endif
}

static void m0_hid_close(M0App *me)
{
#ifdef CVS2Z_M0_MEM16
    me->hid_buttons = 0;
    cvs2_zeebo_maple_set_buttons(0);
#endif
    if (me->joystick != NULL) {
        IHIDDevice_Release(me->joystick);
        me->joystick = NULL;
    }
    me->hid_poll_error_logged = FALSE;
    if (me->hid != NULL) {
        IHID_Release(me->hid);
        me->hid = NULL;
    }
}

static void m0_hid_open(M0App *me)
{
    int handles[4];
    int count = 0;
    int result;

    if (me->hid == NULL) {
        result = ISHELL_CreateInstance(me->app.m_pIShell, AEECLSID_HID,
                                       (void **)&me->hid);
        if (result != SUCCESS || me->hid == NULL) {
            DBGPRINTF("cvs2z-m0: IHID CreateInstance failed %d", result);
            me->hid = NULL;
            return;
        }
    }
    if (me->joystick != NULL) {
        return;
    }

    result = IHID_GetConnectedDevices(me->hid, AEEUID_HID_Joystick_Device,
                                      handles, 4, &count);
    if (result != SUCCESS || count <= 0) {
        DBGPRINTF("cvs2z-m0: no joystick result=%d count=%d", result, count);
        return;
    }
    result = IHID_CreateDevice(me->hid, handles[0], &me->joystick);
    if (result != SUCCESS || me->joystick == NULL) {
        DBGPRINTF("cvs2z-m0: CreateDevice failed %d", result);
        me->joystick = NULL;
        return;
    }
    {
        AEEHIDDeviceInfo info;
        int buttons = 0;
        info.nDeviceType = 0;
        info.wProductID = 0;
        info.wVendorID = 0;
        info.bBluetoothDevice = FALSE;
        (void)IHIDDevice_GetDeviceInfo(me->joystick, &info);
        (void)IHIDDevice_GetNumberOfButtons(me->joystick, &buttons);
        DBGPRINTF("cvs2z-m0: joystick handle=%d buttons=%d vid=%x pid=%x",
                  handles[0], buttons, info.wVendorID, info.wProductID);
    }
}

static uint32 m0_pad_bit(uint32 uid)
{
#ifdef CVS2Z_M0_MEM16
    switch (uid) {
    case AEEUID_HIDJoystick_DPad_Up: return PDD_DGT_KU;
    case AEEUID_HIDJoystick_DPad_Down: return PDD_DGT_KD;
    case AEEUID_HIDJoystick_DPad_Left: return PDD_DGT_KL;
    case AEEUID_HIDJoystick_DPad_Right: return PDD_DGT_KR;
    case AEEUID_HIDJoystick_Start: return PDD_DGT_ST;
    /* The Zeebo pad reports its printed button 1 as BREW Button_2. */
    case AEEUID_HIDJoystick_Button_1: return PDD_DGT_TB;
    case AEEUID_HIDJoystick_Button_2: return PDD_DGT_TA;
    case AEEUID_HIDJoystick_Button_3: return PDD_DGT_TX;
    case AEEUID_HIDJoystick_Button_4: return PDD_DGT_TY;
    case AEEUID_HIDJoystick_Left_Shoulder_Upper: return PDD_DGT_TL;
    case AEEUID_HIDJoystick_Right_Shoulder_Upper: return PDD_DGT_TR;
    case AEEUID_HIDJoystick_Left_Shoulder_Lower: return PDD_DGT_TZ;
    case AEEUID_HIDJoystick_Right_Shoulder_Lower: return PDD_DGT_TC;
    default: return 0;
    }
#else
    (void)uid;
    return 0;
#endif
}

#ifdef CVS2Z_M0_MEM16
static void m0_game_input_publish(M0App *me)
{
    uint32 buttons;
    if (!me->game_ready) return;
#ifdef CVS2Z_PRESS_SCRIPT
    {
        uint32 logical_frame = game_probe_frame_count();
        buttons = cvs2_frame_input_buttons(CVS2Z_PRESS_SCRIPT, logical_frame);
        if (!me->script_state_logged || buttons != me->script_buttons) {
            DBGPRINTF("cvs2z-script: frame=%lu p1=%08lx",
                      (unsigned long)logical_frame, (unsigned long)buttons);
            me->script_buttons = buttons;
            me->script_state_logged = TRUE;
        }
    }
#else
    buttons = me->hid_buttons;
#endif
    cvs2_zeebo_maple_set_buttons(buttons);
}
#endif

static void m0_hid_poll(M0App *me)
{
    int i;
    if (me->joystick == NULL) {
#ifdef CVS2Z_M0_MEM16
        me->hid_buttons = 0;
        m0_game_input_publish(me);
#endif
        return;
    }
    for (i = 0; i < 8; i++) {
        AEEHIDButtonInfo button;
        uint32 timestamp = 0;
        boolean dropped = FALSE;
        int result;
        button.nButtonID = 0;
        button.nState = 0;
        button.nButtonUID = 0;
        button.nButtonMin = 0;
        button.nButtonMax = 0;
        result = IHIDDevice_GetNextButtonEvent(me->joystick, &button,
                                               &timestamp, &dropped);
        /* SDK docs say AEE_ENOMORE; the zeebx HLE returns EFAILED for an empty queue. */
        if (result == AEE_ENOMORE || result == EFAILED) {
            break;
        }
        if (result != SUCCESS) {
            if (!me->hid_poll_error_logged) {
                DBGPRINTF("cvs2z-m0: HID event poll failed %d", result);
                me->hid_poll_error_logged = TRUE;
            }
            break;
        }
#ifdef CVS2Z_M0_MEM16
        {
            uint32 bit = m0_pad_bit(button.nButtonUID);
            if (bit != 0) {
                if (button.nState) me->hid_buttons |= bit;
                else me->hid_buttons &= ~bit;
            }
        }
#endif
        me->hid_events++;
        me->color_flip = !me->color_flip;
        if (me->hid_events <= 16) {
            DBGPRINTF("cvs2z-m0: HID uid=%x state=%d time=%lu dropped=%d",
                      button.nButtonUID, button.nState,
                      (unsigned long)timestamp, dropped);
        }
    }
#ifdef CVS2Z_M0_MEM16
    m0_game_input_publish(me);
#endif
}

static boolean m0_open_gl(M0App *me)
{
    EGLConfig config = 0;
    EGLint config_count = 0;
    EGLint attrs[] = {
        EGL_RED_SIZE, 5,
        EGL_GREEN_SIZE, 6,
        EGL_BLUE_SIZE, 5,
        EGL_DEPTH_SIZE, 16,
        EGL_STENCIL_SIZE, 0,
        EGL_NONE
    };
    IBitmap *device_bitmap = NULL;
    IDIB *dib = NULL;
    EGLint w = 640;
    EGLint h = 480;

    if (EGL_Init(me->app.m_pIShell) != SUCCESS) {
        DBGPRINTF("cvs2z-m0: EGL_Init failed");
        return FALSE;
    }
    me->sdk_ready = TRUE;
    if (GLES_Init(me->app.m_pIShell) != SUCCESS) {
        DBGPRINTF("cvs2z-m0: GLES_Init failed");
        m0_close_gl(me);
        return FALSE;
    }

    me->display = eglGetDisplay((NativeDisplayType)me->app.m_pIDisplay);
    if (me->display == EGL_NO_DISPLAY ||
        !eglInitialize(me->display, NULL, NULL) ||
        !eglChooseConfig(me->display, attrs, &config, 1, &config_count) ||
        config_count < 1) {
        DBGPRINTF("cvs2z-m0: EGL setup failed err=%x", eglGetError());
        m0_close_gl(me);
        return FALSE;
    }

    if (IDISPLAY_GetDeviceBitmap(me->app.m_pIDisplay, &device_bitmap) != SUCCESS ||
        device_bitmap == NULL ||
        IBITMAP_QueryInterface(device_bitmap, AEECLSID_DIB, (void **)&dib) != SUCCESS ||
        dib == NULL) {
        DBGPRINTF("cvs2z-m0: could not get display DIB");
        if (dib != NULL) {
            IDIB_Release(dib);
        }
        if (device_bitmap != NULL) {
            IBITMAP_Release(device_bitmap);
        }
        m0_close_gl(me);
        return FALSE;
    }

    me->surface = eglCreateWindowSurface(me->display, config,
                                         (NativeWindowType)dib, NULL);
    IDIB_Release(dib);
    IBITMAP_Release(device_bitmap);
    if (me->surface == EGL_NO_SURFACE) {
        DBGPRINTF("cvs2z-m0: eglCreateWindowSurface failed err=%x", eglGetError());
        m0_close_gl(me);
        return FALSE;
    }

    me->context = eglCreateContext(me->display, config, EGL_NO_CONTEXT, NULL);
    if (me->context == EGL_NO_CONTEXT ||
        !eglMakeCurrent(me->display, me->surface, me->surface, me->context)) {
        DBGPRINTF("cvs2z-m0: context setup failed err=%x", eglGetError());
        m0_close_gl(me);
        return FALSE;
    }

    (void)eglQuerySurface(me->display, me->surface, EGL_WIDTH, &w);
    (void)eglQuerySurface(me->display, me->surface, EGL_HEIGHT, &h);
    if (w <= 0 || h <= 0) {
        w = 640;
        h = 480;
    }
    me->width = (uint32)w;
    me->height = (uint32)h;
    glViewport(0, 0, w, h);
#ifdef CVS2Z_M0_MEM16
    cvs2_rd_gles_reset();
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColorx(0, 0, 0, 0x10000);
    glClearDepthx(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    (void)eglSwapBuffers(me->display, me->surface);
#endif
    me->gl_ready = TRUE;

    {
        const GLubyte *version = glGetString(GL_VERSION);
        DBGPRINTF("cvs2z-m0: GL version=%s size=%lux%lu",
                  version != NULL ? (const char *)version : "(null)",
                  (unsigned long)me->width, (unsigned long)me->height);
    }
    m0_log_heap("after EGL");
    return TRUE;
}

static void m0_close_gl(M0App *me)
{
#ifdef CVS2Z_M0_MEM16
    if (me->gl_ready) {
        cvs2_rd_gles_reset();
    }
#endif
    me->gl_ready = FALSE;
    if (me->display != EGL_NO_DISPLAY) {
        if (me->context != EGL_NO_CONTEXT) {
            (void)eglMakeCurrent(me->display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                                 EGL_NO_CONTEXT);
        }
        if (me->surface != EGL_NO_SURFACE) {
            (void)eglDestroySurface(me->display, me->surface);
        }
        if (me->context != EGL_NO_CONTEXT) {
            (void)eglDestroyContext(me->display, me->context);
        }
        (void)eglTerminate(me->display);
    }
    me->display = EGL_NO_DISPLAY;
    me->surface = EGL_NO_SURFACE;
    me->context = EGL_NO_CONTEXT;
    if (me->sdk_ready) {
        EGL_Release();           /* also releases the GLES SDK wrapper */
        me->sdk_ready = FALSE;
    }
}

static void m0_timer(IApplet *pi)
{
    M0App *me = (M0App *)pi;
    uint32 callback_start_ms = GETUPTIMEMS();
    uint32 swap_start_ms;
    uint32 swap_ms;
    uint32 callback_work_ms;
#ifdef CVS2Z_M0_MEM16
    uint32 frame_game_ms = 0;
    uint32 frame_rd_submit_ms = 0;
#endif

    m0_hid_poll(me);
    if (!me->joystick && (me->frames % M0_REPORT_FRAMES) == 0) {
        m0_hid_open(me);
    }
    if (!me->gl_ready && !m0_open_gl(me)) {
        callback_work_ms = GETUPTIMEMS() - callback_start_ms;
        m0_pacing_report(me, callback_start_ms, FALSE, callback_work_ms, 0);
        m0_schedule(me, m0_next_delay(callback_start_ms));
        return;
    }

#ifdef CVS2Z_M0_MEM16
    if (me->game_ready) {
        glClearColorx(0, 0, 0, 0x10000);
    } else
#endif
    if (me->color_flip) {
        glClearColorx(0x0000, 0x18000, 0x10000, 0x10000);
    } else {
        glClearColorx(0x10000, 0x08000, 0x0000, 0x10000);
    }
    glClearDepthx(0);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
#ifdef CVS2Z_M0_MEM16
    if (me->game_ready) {
        (void)game_probe_frame();
        game_probe_take_timing(&frame_game_ms, &frame_rd_submit_ms);
        me->pacing_window_game_ms += frame_game_ms;
        me->pacing_window_rd_submit_ms += frame_rd_submit_ms;
    }
#endif
#ifdef CVS2Z_GLES_SMOKE
#ifdef CVS2Z_M0_MEM16
    if (!me->game_ready) {
        cvs2_gles_smoke_draw();
    }
#else
    cvs2_gles_smoke_draw();
#endif
#endif
    swap_start_ms = GETUPTIMEMS();
    if (!eglSwapBuffers(me->display, me->surface)) {
        swap_ms = GETUPTIMEMS() - swap_start_ms;
        DBGPRINTF("cvs2z-m0: swap failed err=%x", eglGetError());
        m0_close_gl(me);
        callback_work_ms = GETUPTIMEMS() - callback_start_ms;
        m0_pacing_report(me, callback_start_ms, FALSE, callback_work_ms, swap_ms);
        m0_schedule(me, m0_next_delay(callback_start_ms));
        return;
    }
    swap_ms = GETUPTIMEMS() - swap_start_ms;

    me->frames++;
    if ((me->frames % M0_REPORT_FRAMES) == 0) {
        m0_log_heap("timer");
        DBGPRINTF("cvs2z-m0: frame=%lu keys=%lu hid_events=%lu",
                  (unsigned long)me->frames,
                  (unsigned long)me->key_seen,
                  (unsigned long)me->hid_events);
    }
    callback_work_ms = GETUPTIMEMS() - callback_start_ms;
    m0_pacing_report(me, callback_start_ms, TRUE, callback_work_ms, swap_ms);
    m0_schedule(me, m0_next_delay(callback_start_ms));
}

#ifdef CVS2Z_AUDIO_PROBE
#ifdef CVS2Z_AUDIO_PROBE_FULLPATH
#define M0_AUDIO_PROBE_ROOT "fs:/mod/199261267/DPWWW/"
#else
#define M0_AUDIO_PROBE_ROOT "DPWWW/"
#endif
#ifdef CVS2Z_AUDIO_PROBE_ADPCM
#define M0_AUDIO_MEDIA_CLSID AEECLSID_MEDIAADPCM
#ifdef CVS2Z_AUDIO_PROBE_BUFFER
static const char m0_audio_filename[] = M0_AUDIO_PROBE_ROOT "TONE_ADPCM.WAV";
#else
static const char m0_audio_filename[] = M0_AUDIO_PROBE_ROOT "ADX_NOIS.WAV";
#endif
#elif defined(CVS2Z_AUDIO_PROBE_PCM)
#define M0_AUDIO_MEDIA_CLSID AEECLSID_MEDIAPCM
static const char m0_audio_filename[] = M0_AUDIO_PROBE_ROOT "TONE.WAV";
#else
#define M0_AUDIO_MEDIA_CLSID AEECLSID_MEDIAMIDI
static const char m0_audio_filename[] = M0_AUDIO_PROBE_ROOT "BGM.MID";
#endif

#ifdef CVS2Z_AUDIO_PROBE_BUFFER
static uint8 m0_audio_buffer[128u * 1024u];
static uint32 m0_audio_buffer_size;
#ifdef CVS2Z_AUDIO_PROBE_PAK
static volatile uint8 m0_audio_pak_index[CVS2_PAK_INDEX_CAPACITY];
#endif

static boolean m0_audio_read_buffer(M0App *me)
{
#ifdef CVS2Z_AUDIO_PROBE_PAK
    CVS2BrewPak pak;
    uint32 lba = 0;
    uint32 bytes = 0;
    uint32 got;

    if (!cvs2_brew_pak_open(&pak, me->app.m_pIShell, "CVS2DISC.PAK",
                            m0_audio_pak_index, sizeof(m0_audio_pak_index))) {
        DBGPRINTF("cvs2z-audio: PAK open failed");
        return FALSE;
    }
    if (!cvs2_brew_pak_file(&pak, m0_audio_filename, &lba, &bytes) ||
        bytes == 0 || bytes > sizeof(m0_audio_buffer)) {
        DBGPRINTF("cvs2z-audio: PAK entry missing/oversize %s", m0_audio_filename);
        cvs2_brew_pak_close(&pak);
        return FALSE;
    }
    got = cvs2_brew_pak_read(&pak, lba, bytes, 0, m0_audio_buffer, bytes);
    cvs2_brew_pak_close(&pak);
    if (got != bytes) {
        DBGPRINTF("cvs2z-audio: PAK short read got=%lu want=%lu",
                  (unsigned long)got, (unsigned long)bytes);
        return FALSE;
    }
    m0_audio_buffer_size = bytes;
    DBGPRINTF("cvs2z-audio: PAK buffer bytes=%lu",
              (unsigned long)m0_audio_buffer_size);
    return TRUE;
#else
    IFileMgr *filemgr = NULL;
    IFile *file = NULL;
    FileInfo info;
    int result;
    int got;
    uint32 done = 0;

    result = ISHELL_CreateInstance(me->app.m_pIShell, AEECLSID_FILEMGR,
                                  (void **)&filemgr);
    if (result != SUCCESS || filemgr == NULL) {
        DBGPRINTF("cvs2z-audio: IFileMgr create rc=%d", result);
        return FALSE;
    }
    file = IFILEMGR_OpenFile(filemgr, m0_audio_filename, _OFM_READ);
    if (file == NULL || IFILE_GetInfo(file, &info) != SUCCESS ||
        info.dwSize == 0 || info.dwSize > sizeof(m0_audio_buffer)) {
        DBGPRINTF("cvs2z-audio: IFile open/info failed");
        if (file != NULL) IFILE_Release(file);
        IFILEMGR_Release(filemgr);
        return FALSE;
    }
    while (done < info.dwSize) {
        got = IFILE_Read(file, (char *)m0_audio_buffer + done,
                         info.dwSize - done);
        if (got <= 0 || (uint32)got > info.dwSize - done) {
            break;
        }
        done += (uint32)got;
    }
    IFILE_Release(file);
    IFILEMGR_Release(filemgr);
    if (done != info.dwSize) {
        DBGPRINTF("cvs2z-audio: IFile short read got=%lu want=%lu",
                  (unsigned long)done, (unsigned long)info.dwSize);
        return FALSE;
    }
    m0_audio_buffer_size = done;
    DBGPRINTF("cvs2z-audio: IFile buffer bytes=%lu",
              (unsigned long)m0_audio_buffer_size);
    return TRUE;
#endif
}
#endif

static void m0_audio_stop(M0App *me)
{
    if (me->media != NULL) {
        (void)IMEDIA_Stop(me->media);
        IMEDIA_Release(me->media);
        me->media = NULL;
    }
}

static void m0_audio_start(M0App *me)
{
    AEEMediaData data;
    int result;

    if (me->media != NULL) {
        return;
    }
#ifdef CVS2Z_AUDIO_PROBE_BUFFER
    if (!m0_audio_read_buffer(me)) {
        return;
    }
#endif
    result = ISHELL_CreateInstance(me->app.m_pIShell, M0_AUDIO_MEDIA_CLSID,
                                   (void **)&me->media);
    if (result != SUCCESS || me->media == NULL) {
        DBGPRINTF("cvs2z-audio: create media class=%x failed rc=%d",
                  (unsigned)M0_AUDIO_MEDIA_CLSID, result);
        me->media = NULL;
        return;
    }
#ifdef CVS2Z_AUDIO_PROBE_BUFFER
    data.clsData = MMD_BUFFER;
    data.pData = m0_audio_buffer;
    data.dwSize = m0_audio_buffer_size;
    result = IMEDIA_SetMediaData(me->media, &data);
    DBGPRINTF("cvs2z-audio: set buffer bytes=%lu rc=%d",
              (unsigned long)m0_audio_buffer_size, result);
#else
    data.clsData = MMD_FILE_NAME;
    data.pData = (void *)m0_audio_filename;
    data.dwSize = 0;
    result = IMEDIA_SetMediaData(me->media, &data);
    DBGPRINTF("cvs2z-audio: set file=%s rc=%d", m0_audio_filename, result);
#endif
    if (result != SUCCESS) {
        m0_audio_stop(me);
        return;
    }
    result = IMEDIA_Play(me->media);
    DBGPRINTF("cvs2z-audio: play rc=%d", result);
}
#endif

static boolean m0_handle_event(IApplet *pi, AEEEvent event, uint16 wparam,
                               uint32 dparam)
{
    M0App *me = (M0App *)pi;
    (void)dparam;

    switch (event) {
    case EVT_APP_START:
    case EVT_APP_RESUME:
        DBGPRINTF("cvs2z-m0: lifecycle start/resume event=%x", (unsigned)event);
        m0_log_heap("start");
        m0_probe_game_ram();
        me->game_ready = m0_probe_dc_board(me);
        m0_hid_open(me);
        if (!me->gl_ready) {
            (void)m0_open_gl(me);
        }
#ifdef CVS2Z_AUDIO_PROBE
        m0_audio_start(me);
#endif
        me->pacing_window_start_ms = 0;
        me->pacing_window_timers = 0;
        me->pacing_window_swaps = 0;
        me->pacing_window_work_ms = 0;
        me->pacing_window_game_ms = 0;
        me->pacing_window_rd_submit_ms = 0;
        me->pacing_window_swap_ms = 0;
        m0_schedule(me, M0_FRAME_MS);
        return TRUE;
    case EVT_APP_NO_SLEEP:
        return TRUE;
    case EVT_KEY:
        me->key_seen++;
        me->color_flip = !me->color_flip;
        return TRUE;
    case EVT_APP_SUSPEND:
    case EVT_APP_STOP:
        DBGPRINTF("cvs2z-m0: lifecycle suspend/stop event=%x", (unsigned)event);
        ISHELL_CancelTimer(me->app.m_pIShell, (PFNNOTIFY)m0_timer, (void *)me);
#ifdef CVS2Z_AUDIO_PROBE
        m0_audio_stop(me);
#endif
        m0_stop_dc_board(me);
        m0_hid_close(me);
        m0_close_gl(me);
        return TRUE;
    default:
        return FALSE;
    }
}

static void m0_free_app_data(IApplet *pi)
{
    M0App *me = (M0App *)pi;
    ISHELL_CancelTimer(me->app.m_pIShell, (PFNNOTIFY)m0_timer, (void *)me);
#ifdef CVS2Z_AUDIO_PROBE
    m0_audio_stop(me);
#endif
    m0_stop_dc_board(me);
    m0_hid_close(me);
    m0_close_gl(me);
}

int AEEClsCreateInstance(AEECLSID clsid, IShell *shell, IModule *module,
                         void **object)
{
    M0App *me = NULL;

    *object = NULL;
#ifdef CVS2Z_AUDIO_PROBE
    if (clsid != AEECLSID_CVS2Z_AUDIO) {
#else
    if (clsid != AEECLSID_CVS2Z_M0) {
#endif
        return EFAILED;
    }
    if (!AEEApplet_New(sizeof(M0App), clsid, shell, module, (IApplet **)&me,
                       (AEEHANDLER)m0_handle_event,
                       (PFNFREEAPPDATA)m0_free_app_data)) {
        return EFAILED;
    }

    me->display = EGL_NO_DISPLAY;
    me->surface = EGL_NO_SURFACE;
    me->context = EGL_NO_CONTEXT;
    me->width = 0;
    me->height = 0;
    me->frames = 0;
    me->key_seen = 0;
    me->hid_events = 0;
    me->hid_buttons = 0;
    me->hid = NULL;
    me->joystick = NULL;
#ifdef CVS2Z_AUDIO_PROBE
    me->media = NULL;
#endif
    me->hid_poll_error_logged = FALSE;
    me->sdk_ready = FALSE;
    me->gl_ready = FALSE;
    me->color_flip = FALSE;
#ifdef CVS2Z_M0_MEM16
    me->game_ready = FALSE;
#endif
    *object = me;
    return SUCCESS;
}
