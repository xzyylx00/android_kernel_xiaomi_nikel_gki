#pragma once

/* Minimal host shim for the Android log macros used by IioSensor.cpp. */
#include <cstdio>

#define ALOGI(...)                              \
    do {                                        \
        std::fprintf(stderr, "I/IIO: ");        \
        std::fprintf(stderr, __VA_ARGS__);      \
        std::fprintf(stderr, "\n");             \
    } while (0)
#define ALOGW(...)                              \
    do {                                        \
        std::fprintf(stderr, "W/IIO: ");        \
        std::fprintf(stderr, __VA_ARGS__);      \
        std::fprintf(stderr, "\n");             \
    } while (0)
#define ALOGE(...)                              \
    do {                                        \
        std::fprintf(stderr, "E/IIO: ");        \
        std::fprintf(stderr, __VA_ARGS__);      \
        std::fprintf(stderr, "\n");             \
    } while (0)
