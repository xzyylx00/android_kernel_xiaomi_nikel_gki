/*
 * NDK compatibility shim.
 *
 * AIBinder_markVintfStability() is an LLNDK entry point exported by
 * libbinder_ndk.so, but it is not part of the public NDK headers.  The AIDL
 * generated code calls it when BINDER_STABILITY_SUPPORT is defined.
 */

#pragma once

#include <android/binder_ibinder.h>

extern "C" void AIBinder_markVintfStability(AIBinder* binder);
