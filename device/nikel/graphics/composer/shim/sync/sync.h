#pragma once

#include <time.h>

#include <cstdint>

// Legacy libsync API.  The NDK only ships the modern <android/sync.h>
// (sync_merge/sync_file_info); sync fences are pollable, so sync_wait() is
// straightforward.
int sync_wait(int fd, int timeout);
