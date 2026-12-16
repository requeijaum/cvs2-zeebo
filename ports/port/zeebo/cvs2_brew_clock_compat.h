#ifndef CVS2_BREW_CLOCK_COMPAT_H
#define CVS2_BREW_CLOCK_COMPAT_H

#include <time.h>

#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif

/* Profiling timestamps are intentionally zero in the M0 I/O-path probe. */
int clock_gettime(int clock_id, struct timespec *ts);

#endif
