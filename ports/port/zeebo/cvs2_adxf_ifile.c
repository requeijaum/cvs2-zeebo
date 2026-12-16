#include "dc_sdk.h"

#define CVS2_ADXF_MAX 4
#define ADXF_LOCAL_STOP 1
#define ADXF_LOCAL_READING 2

typedef struct _adx_fs {
    GDFS gd;
    Sint32 stat;
    unsigned asked;
} CVS2Adxf;

static CVS2Adxf adxf_handles[CVS2_ADXF_MAX];

ADXF ADXF_Open(char *fname, void *atr)
{
    unsigned i;
    (void)atr;
    for (i = 0; i < CVS2_ADXF_MAX; i++) {
        if (adxf_handles[i].gd == NULL) {
            GDFS gd = gdFsOpen(fname, NULL);
            if (gd == NULL) {
                return NULL;
            }
            adxf_handles[i].gd = gd;
            adxf_handles[i].stat = ADXF_LOCAL_STOP;
            adxf_handles[i].asked = 0;
            return (ADXF)&adxf_handles[i];
        }
    }
    return NULL;
}

void ADXF_Close(ADXF adxf)
{
    CVS2Adxf *h = (CVS2Adxf *)adxf;
    if (h != NULL && h->gd != NULL) {
        gdFsClose(h->gd);
        h->gd = NULL;
        h->stat = ADXF_LOCAL_STOP;
        h->asked = 0;
    }
}

Sint32 ADXF_GetFsizeSct(ADXF adxf)
{
    CVS2Adxf *h = (CVS2Adxf *)adxf;
    Sint32 size = 0;
    if (h == NULL || h->gd == NULL || !gdFsGetFileSize(h->gd, &size) || size < 0) {
        return 0;
    }
    return (size + GDD_SCT_SIZE - 1) / GDD_SCT_SIZE;
}

Sint32 ADXF_ReadNw32(ADXF adxf, Sint32 nsct, void *buf)
{
    CVS2Adxf *h = (CVS2Adxf *)adxf;
    if (h == NULL || h->gd == NULL || nsct < 0 || buf == NULL) {
        if (h != NULL) {
            h->stat = ADXF_STAT_ERROR;
        }
        return 0;
    }
    h->asked = 0;
    h->stat = gdFsRead(h->gd, nsct, buf) == GDD_ERR_OK ?
              ADXF_STAT_READEND : ADXF_STAT_ERROR;
    return nsct;
}

void ADXF_Stop(ADXF adxf)
{
    CVS2Adxf *h = (CVS2Adxf *)adxf;
    if (h != NULL && h->gd != NULL && h->stat == ADXF_LOCAL_READING) {
        h->stat = ADXF_LOCAL_STOP;
    }
}

Sint32 ADXF_GetStat(ADXF adxf)
{
    CVS2Adxf *h = (CVS2Adxf *)adxf;
    if (h == NULL || h->gd == NULL) {
        return ADXF_STAT_ERROR;
    }
    return h->stat;
}

void ADXF_Finish(void)
{
    unsigned i;
    for (i = 0; i < CVS2_ADXF_MAX; i++) {
        ADXF_Close((ADXF)&adxf_handles[i]);
    }
}
