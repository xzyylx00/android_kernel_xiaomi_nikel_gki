#pragma once

// The retained composer code uses only a couple of libbase thread annotations.
// They are documentation-only for clang; keep them as no-ops for the NDK build.
#define GUARDED_BY(x)
#define EXCLUSIVE_LOCKS_REQUIRED(x)
#define SHARED_LOCKS_REQUIRED(x)
#define REQUIRES(x)
#define LOCKS_EXCLUDED(x)
#define NO_THREAD_SAFETY_ANALYSIS
