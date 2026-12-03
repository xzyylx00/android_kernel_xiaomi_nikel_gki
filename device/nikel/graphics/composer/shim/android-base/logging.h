#pragma once

#include <log/log.h>

#include <cstdlib>

#define CHECK(condition)                                       \
    do {                                                       \
        if (!(condition)) {                                    \
            ALOGE("CHECK failed: %s", #condition);             \
            abort();                                           \
        }                                                      \
    } while (0)

#define CHECK_EQ(a, b) CHECK((a) == (b))
#define CHECK_NE(a, b) CHECK((a) != (b))
#define CHECK_LT(a, b) CHECK((a) < (b))
#define CHECK_LE(a, b) CHECK((a) <= (b))
#define CHECK_GT(a, b) CHECK((a) > (b))
#define CHECK_GE(a, b) CHECK((a) >= (b))
