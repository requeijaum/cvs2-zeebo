#include "AEEStdLib.h"

#define CVS2_STUB_TRACK_MAX 96
static struct {
    const char *name;
    unsigned int count;
} stub_track[CVS2_STUB_TRACK_MAX];
static unsigned int stub_track_used;
static unsigned int stub_track_overflow;

static int stub_name_equal(const char *a, const char *b)
{
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

void host_stub(const char *name)
{
    unsigned int i;
    for (i = 0; i < stub_track_used; i++) {
        if (stub_name_equal(stub_track[i].name, name)) {
            stub_track[i].count++;
            return;
        }
    }
    if (stub_track_used < CVS2_STUB_TRACK_MAX) {
        stub_track[stub_track_used].name = name;
        stub_track[stub_track_used].count = 1;
        stub_track_used++;
    } else {
        stub_track_overflow++;
    }
}

void host_stub_report(void)
{
    unsigned int i;
    for (i = 0; i < stub_track_used; i++) {
        if (stub_track[i].count != 0) {
            DBGPRINTF("cvs2z-stub: %s x%lu", stub_track[i].name,
                      (unsigned long)stub_track[i].count);
            stub_track[i].count = 0;
        }
    }
    if (stub_track_overflow != 0) {
        DBGPRINTF("cvs2z-stub: overflow x%lu", (unsigned long)stub_track_overflow);
        stub_track_overflow = 0;
    }
}

__attribute__((weak)) int ADXF_Close(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXF_Finish(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXF_GetFsizeSct(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXF_GetStat(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXF_Open(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXF_ReadNw32(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXF_Stop(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_Create(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_ExecServer(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_GetErrCode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_Init(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_Pause(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_SetAutoRcvr(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_SetOutVol(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_StartFname(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int ADXT_Stop(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int abs(void) { host_stub(__func__); return 0; }
__attribute__((weak)) void abort(void) { }
__attribute__((weak)) int __aeabi_unwind_cpp_pr0(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int __aeabi_unwind_cpp_pr1(void) { host_stub(__func__); return 0; }

extern void *malloc(unsigned int size);
void *calloc(unsigned int n, unsigned int size)
{
    unsigned int total = n * size;
    unsigned char *p = (unsigned char *)malloc(total);
    unsigned int i;
    if (p != (void *)0) {
        for (i = 0; i < total; i++) {
            p[i] = 0;
        }
    }
    return p;
}

void *stderr;
void *_impure_ptr;
int fprintf(void *stream, const char *fmt, ...)
{
    (void)stream;
    (void)fmt;
    return 0;
}

__attribute__((weak)) int board_resim(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buAnalyzeBackupFileImage(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buExit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buGetDiskFree(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buGetFileInfo(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buGetFileSize(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buIsExistFile(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buLoadFile(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buMakeBackupFileImage(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buMountDisk(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buSaveFile(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buSetCompleteCallback(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int buUnmount(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int cache_inv(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int cache_purge(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int host_set_imask(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int host_unlock(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int kmyCopyToTextureRom(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlArcTan(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlArcTan2(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlCalcPoint(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlCommonTextureReloadA(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlCos(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlCreateVertexBuffer(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlDispStripCoordMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlDispStripFreeTexture(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlDispStripInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlDispStripLoadTexture(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlDispStripSetPalette(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlDispStripTexTrnsl(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlDispStripTrnsl(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlFogDensity(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlFogDensityF(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlFogTableColor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlFogTableOff(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlFogTableSet(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlFreeCommonTextureAll(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlFreePaletteAll(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlGetMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlInitCommonTexture(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlInitMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlInitPalette(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlInitPrint(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlInitSprite(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightDiffuse(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightDir(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightGlobalAmbient(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightSwitch(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightType(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLightViewTrans(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLoadCorePaletteData(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLoadMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLocate(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlLookAt(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlMakeModelViewProjectMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlMatrixMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPut(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutInitTexture(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutLoadTexture(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutMLUseViewMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutMLUseViewMatrixTrnsl(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutMvSetIntensity(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutMvSetMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutSetFadeColor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutSetGlobalAmbience(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutSetLightDirectionV(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutTrnsl(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutUseViewMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlObjPutUseViewMatrixTrnsl(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPaletteDirectMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPerspective(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPerspectiveX(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPopMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPrintColor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPrintf(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPrnIndentOn(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPushMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlPuts(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlRotateAX(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlRotateAY(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlRotateAZ(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlScaleV(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlScreenPoint(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetBackColor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetBackColorZ(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetBorderColor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetCommonTextureOffset(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetFilterMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetFontSize(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetIntrFunction(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetPaletteData(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetPaletteMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetScaleFactor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetTrnslMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSetWindowSize(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlShiftPerspective(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSin(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSprPut(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSpriteLoadTexture(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSpriteLoadTextureOnce(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSpriteSetImaginaryScreenSize(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysCreatePunchBuffer(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysMetricsCpuPowerStart(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysMetricsInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysSetAutoSortMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysSetDirectListTypeLatency2V(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysSetTextureSize(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysSetVertexBufferBaseAddress(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlSysUseLatency2V(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlTan(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlTranslateV(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlUnitMatrix(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlWaitVSync(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nl_lz_unpack16(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nl_texture_loadflag(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nl_texture_param(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndControlChange(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndGetPackInfo(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndPackFree(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndPackLoad(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndSeqRequest(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndStreamInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int nlsndSystemControl(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdExecPeripheralServer(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdExitPeripheral(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdGetPeripheral(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdGetPeripheralInfo(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdInitPeripheral(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdKbdExit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdKbdGetData(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdKbdInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdLcdGetDirection(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdVibMxIsReady(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdVibMxStart(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdVibMxStop(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdVmsLcdIsReady(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int pdVmsLcdWrite(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int sprintf(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int sqrtf(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int state_resim_nodraw(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int strcat(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int strchr(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int strcspn(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int strncpy(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int strstr(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syBtExit(void) { DBGPRINTF("cvs2z-stub: syBtExit invoked"); host_stub(__func__); return 0; }
__attribute__((weak)) int syCacheOCWB(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syCblCheck(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syCfgExit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syCfgGetIndividualID(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syCfgGetSoundMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syCfgInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syCfgSetSoundMode(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syHwFinish(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syHwInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syHwInit2(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syMallocFinish(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syMallocInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syRtcDateToCount(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syRtcGetDate(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syRtcInit(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syStartGlobalConstructor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syStartGlobalDestructor(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syTmrCountToMicro(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syTmrDiffCount(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syTmrGenSetClock(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syTmrGenStart(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int syTmrGetCount(void) { host_stub(__func__); return 0; }
__attribute__((weak)) int vsprintf(void) { host_stub(__func__); return 0; }
