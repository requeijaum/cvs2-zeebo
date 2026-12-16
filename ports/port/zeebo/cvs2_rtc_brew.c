#include <stdint.h>

#include "AEEStdLib.h"
#include "AEEShell.h"
#include "naomi_host.h"
#include "shinobi.h"

/* Declared by shinobi.h only for TARGET_DC; this file is the DC-side shim. */
Sint32 syRtcDateToCount(SYS_RTC_DATE *date, Uint32 *count);

#define UNIX_TO_BREW_EPOCH_SECONDS 315964800ULL

static Sint32 rtc_get_brew_seconds(uint32 *brew_seconds, uint32 *unix_seconds)
{
#if defined(CVS2Z_FIXED_CLOCK_EPOCH)
    uint64_t unix_time = (uint64_t)CVS2Z_FIXED_CLOCK_EPOCH +
                         host_time_us() / 1000000ULL;
    if (unix_time < UNIX_TO_BREW_EPOCH_SECONDS ||
        unix_time - UNIX_TO_BREW_EPOCH_SECONDS > 0xffffffffULL) {
        return -1;
    }
    *brew_seconds = (uint32)(unix_time - UNIX_TO_BREW_EPOCH_SECONDS);
    if (unix_seconds != NULL) {
        *unix_seconds = (uint32)unix_time;
    }
#else
    uint32 brew_time = GETTIMESECONDS();
    *brew_seconds = brew_time;
    if (unix_seconds != NULL) {
        *unix_seconds = (uint32)(brew_time + UNIX_TO_BREW_EPOCH_SECONDS);
    }
#endif
    return 0;
}

Sint32 syRtcInit(void)
{
    SYS_RTC_DATE date;
    uint32 count = 0;
    uint32 unix_time = 0;
    uint32 brew_time = 0;
    Sint32 rc = rtc_get_brew_seconds(&brew_time, &unix_time);
    if (rc == 0) {
        rc = syRtcGetDate(&date);
    }
    if (rc == 0) {
        rc = syRtcDateToCount(&date, &count);
    }
#if defined(CVS2Z_FIXED_CLOCK_EPOCH)
    if (rc != 0) {
        DBGPRINTF("cvs2z-rtc: invalid fixed clock epoch");
        return -1;
    }
    DBGPRINTF("cvs2z-rtc: unix=%lu brew=%lu date=%04u-%02u-%02u %02u:%02u:%02u dow=%u count=%lu",
              (unsigned long)unix_time, (unsigned long)brew_time,
              (unsigned)date.year, (unsigned)date.month, (unsigned)date.day,
              (unsigned)date.hour, (unsigned)date.minute,
              (unsigned)date.second, (unsigned)date.dayofweek,
              (unsigned long)count);
#else
    /* Match the DC shim: an unavailable wall clock does not block game boot. */
    (void)rc;
#endif
    return 0;
}

Sint32 syRtcGetDate(SYS_RTC_DATE *date)
{
    JulianType julian;
    uint32 brew_seconds, unix_seconds;
    if (date == NULL ||
        rtc_get_brew_seconds(&brew_seconds, &unix_seconds) != 0) {
        return -1;
    }
    GETJULIANDATE(brew_seconds, &julian);
    date->year = (Uint16)julian.wYear;
    date->month = (Uint8)julian.wMonth;
    date->day = (Uint8)julian.wDay;
    date->hour = (Uint8)julian.wHour;
    date->minute = (Uint8)julian.wMinute;
    date->second = (Uint8)julian.wSecond;
    /* Shinobi/tm_wday uses Sunday=0; derive it from Unix days, not JulianType.wWeekDay. */
    date->dayofweek = (Uint8)(((unix_seconds / 86400u) + 4u) % 7u);
    date->ageofmoon = 0;
    return 0;
}

Sint32 syRtcDateToCount(SYS_RTC_DATE *date, Uint32 *count)
{
    int32 year, month, era, year_of_era, day_of_year;
    int64_t days, seconds;
    if (date == NULL || count == NULL || date->month < 1 || date->month > 12 ||
        date->day < 1 || date->day > 31 || date->hour > 23 ||
        date->minute > 59 || date->second > 60) {
        return -1;
    }

    year = (int32)date->year - (date->month <= 2);
    month = (int32)date->month;
    era = year / 400;
    year_of_era = year - era * 400;
    day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 +
                  (int32)date->day - 1;
    days = (int64_t)era * 146097 + year_of_era * 365 + year_of_era / 4 -
           year_of_era / 100 + day_of_year - 719468;
    seconds = days * 86400 + (int64_t)date->hour * 3600 +
              (int64_t)date->minute * 60 + date->second + 631152000LL;
    *count = (Uint32)seconds;
    return 0;
}
