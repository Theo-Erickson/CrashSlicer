#pragma once

// CrashSlicer: the app name shown in the GUI. It is overridden here, in the few .cpp files that
// display it, instead of in libslic3r.h: ~390 files include libslic3r.h, so changing it there would
// make every CrashSlicer build miss the compiler cache that plain OrcaSlicer builds fill.
// Include it after all other includes.
#include "libslic3r/libslic3r.h"

#undef SLIC3R_APP_FULL_NAME
#define SLIC3R_APP_FULL_NAME "CrashSlicer"
