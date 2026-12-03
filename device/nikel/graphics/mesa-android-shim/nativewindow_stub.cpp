/*
 * AOSP-compatible ANativeWindow stubs for Mesa's Android EGL platform.
 *
 * The function bodies mirror frameworks/native/libs/nativewindow/
 * ANativeWindow.cpp (the ten entry points platform_android.c uses).  The
 * internal ANativeWindow struct and inline native_window_* helpers come from
 * AOSP's system/window.h.
 */
#include <errno.h>
#include <string.h>
#include <system/window.h>

static int32_t
nw_query(ANativeWindow *window, int what)
{
   int value;
   int res = window->query(window, what, &value);

   return res < 0 ? res : value;
}

extern "C" {

void
ANativeWindow_acquire(ANativeWindow *window)
{
   window->incStrong((void *)ANativeWindow_acquire);
}

void
ANativeWindow_release(ANativeWindow *window)
{
   window->decStrong((void *)ANativeWindow_acquire);
}

int32_t
ANativeWindow_getFormat(ANativeWindow *window)
{
   return nw_query(window, NATIVE_WINDOW_FORMAT);
}

int
ANativeWindow_setSwapInterval(ANativeWindow *window, int interval)
{
   return window->setSwapInterval(window, interval);
}

int
ANativeWindow_query(const ANativeWindow *window, ANativeWindowQuery what,
                    int *value)
{
   switch (what) {
   case ANATIVEWINDOW_QUERY_MIN_UNDEQUEUED_BUFFERS:
   case ANATIVEWINDOW_QUERY_DEFAULT_WIDTH:
   case ANATIVEWINDOW_QUERY_DEFAULT_HEIGHT:
   case ANATIVEWINDOW_QUERY_TRANSFORM_HINT:
   case ANATIVEWINDOW_QUERY_BUFFER_AGE:
      break;
   case ANATIVEWINDOW_QUERY_MIN_SWAP_INTERVAL:
      *value = window->minSwapInterval;
      return 0;
   case ANATIVEWINDOW_QUERY_MAX_SWAP_INTERVAL:
      *value = window->maxSwapInterval;
      return 0;
   case ANATIVEWINDOW_QUERY_XDPI:
      *value = (int)window->xdpi;
      return 0;
   case ANATIVEWINDOW_QUERY_YDPI:
      *value = (int)window->ydpi;
      return 0;
   default:
      return -EINVAL;
   }
   return window->query(window, (int)what, value);
}

int
ANativeWindow_dequeueBuffer(ANativeWindow *window, ANativeWindowBuffer **buffer,
                            int *fenceFd)
{
   return window->dequeueBuffer(window, buffer, fenceFd);
}

int
ANativeWindow_queueBuffer(ANativeWindow *window, ANativeWindowBuffer *buffer,
                          int fenceFd)
{
   return window->queueBuffer(window, buffer, fenceFd);
}

int
ANativeWindow_cancelBuffer(ANativeWindow *window, ANativeWindowBuffer *buffer,
                           int fenceFd)
{
   return window->cancelBuffer(window, buffer, fenceFd);
}

int
ANativeWindow_setUsage(ANativeWindow *window, uint64_t usage)
{
   return native_window_set_usage(window, usage);
}

int
ANativeWindow_setSharedBufferMode(ANativeWindow *window, bool sharedBufferMode)
{
   return native_window_set_shared_buffer_mode(window, sharedBufferMode);
}

/* The platform code references these; no AHardwareBuffer path is used for
 * pbuffer/gralloc-less bring-up. */
AHardwareBuffer *
ANativeWindowBuffer_getHardwareBuffer(ANativeWindowBuffer *anwb)
{
   (void)anwb;
   return NULL;
}

void
AHardwareBuffer_acquire(AHardwareBuffer *buffer)
{
   (void)buffer;
}

void
AHardwareBuffer_release(AHardwareBuffer *buffer)
{
   (void)buffer;
}

void
AHardwareBuffer_describe(const AHardwareBuffer *buffer,
                         AHardwareBuffer_Desc *outDesc)
{
   (void)buffer;
   if (outDesc)
      memset(outDesc, 0, sizeof(*outDesc));
}

int
AHardwareBuffer_allocate(const AHardwareBuffer_Desc *desc,
                         AHardwareBuffer **outBuffer)
{
   (void)desc;
   if (outBuffer)
      *outBuffer = NULL;
   return -ENOSYS;
}

int
AHardwareBuffer_isSupported(const AHardwareBuffer_Desc *desc)
{
   (void)desc;
   return 0;
}

const native_handle_t *
AHardwareBuffer_getNativeHandle(const AHardwareBuffer *buffer)
{
   (void)buffer;
   return NULL;
}

}
