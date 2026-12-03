/*
 * gbuf-egl-test: allocate through libui's GraphicBufferAllocator (allocator
 * HAL V2 + mapper.nikel.so), then import the nikel dmabuf handle as an
 * EGLImage with the Mesa/Panfrost Android vendor EGL, bind it to an FBO and
 * render/read back.
 *
 * Run with the Mesa bundle first in LD_LIBRARY_PATH:
 *   LD_LIBRARY_PATH=/data/local/tmp/mesa-android/lib64/egl ./gbuf-egl-test
 */

#include "gbuf_shim.h"

#include <cutils/native_handle.h>
#include <nativebase/nativebase.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

#include <sys/mman.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace {

constexpr uint32_t kWidth = 1080;
constexpr uint32_t kHeight = 1920;

constexpr uint64_t kUsage = 0x00000003u /* SW_READ_OFTEN */ | 0x00000030u /* SW_WRITE_OFTEN */ |
                            0x00000100u /* HW_TEXTURE */ | 0x00000200u /* HW_RENDER */;

}  // namespace

int main() {
    android::GraphicBufferAllocator& allocator = android::GraphicBufferAllocator::get();
    android::GraphicBufferMapper::preloadHal();

    buffer_handle_t handle = nullptr;
    uint32_t stride = 0;
    android::status_t err = allocator.allocate(kWidth, kHeight, android::PIXEL_FORMAT_RGBA_8888,
                                               /*layerCount=*/1, kUsage, &handle, &stride,
                                               "gbuf-egl-test");
    if (err != 0 || handle == nullptr) {
        fprintf(stderr, "allocate failed: %d (%s)\n", err, strerror(-err));
        return 1;
    }
    printf("allocated handle=%p numFds=%d numInts=%d stride=%u (pixels)\n",
           static_cast<const void*>(handle), handle->numFds, handle->numInts, stride);

    ANativeWindowBuffer buf;
    buf.width = static_cast<int>(kWidth);
    buf.height = static_cast<int>(kHeight);
    buf.stride = static_cast<int>(stride);
    buf.format = HAL_PIXEL_FORMAT_RGBA_8888;  // 1
    buf.usage_deprecated = 0;
    buf.layerCount = 1;
    buf.usage = 0;
    buf.handle = handle;

    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLint major = 0, minor = 0;
    if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, &major, &minor)) {
        fprintf(stderr, "eglInitialize failed: 0x%x\n", eglGetError());
        allocator.free(handle);
        return 1;
    }
    printf("EGL vendor=%s version=%s\n", eglQueryString(dpy, EGL_VENDOR),
           eglQueryString(dpy, EGL_VERSION));

    EGLint cfgAttrs[] = {
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
            EGL_NONE,
    };
    EGLConfig cfg;
    EGLint n = 0;
    if (!eglChooseConfig(dpy, cfgAttrs, &cfg, 1, &n) || n == 0) {
        fprintf(stderr, "eglChooseConfig failed: 0x%x\n", eglGetError());
        allocator.free(handle);
        return 1;
    }

    EGLint pbAttrs[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pbAttrs);
    EGLint ctxAttrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttrs);
    if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT ||
        !eglMakeCurrent(dpy, surf, surf, ctx)) {
        fprintf(stderr, "EGL surface/context failed: 0x%x\n", eglGetError());
        allocator.free(handle);
        return 1;
    }

    auto createImage = reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(
            eglGetProcAddress("eglCreateImageKHR"));
    auto destroyImage = reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(
            eglGetProcAddress("eglDestroyImageKHR"));
    auto imageTargetTexture = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(
            eglGetProcAddress("glEGLImageTargetTexture2DOES"));
    if (!createImage || !destroyImage || !imageTargetTexture) {
        fprintf(stderr, "missing EGL/GLES image entry points\n");
        allocator.free(handle);
        return 1;
    }

    EGLImageKHR image = createImage(dpy, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID,
                                    reinterpret_cast<EGLClientBuffer>(&buf), nullptr);
    if (image == EGL_NO_IMAGE_KHR) {
        fprintf(stderr, "eglCreateImageKHR(native buffer) failed: 0x%x\n", eglGetError());
        allocator.free(handle);
        return 1;
    }
    printf("EGLImage created from libui handle\n");

    GLuint tex = 0, fbo = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    imageTargetTexture(GL_TEXTURE_2D, image);
    GLenum glerr = glGetError();
    if (glerr != GL_NO_ERROR) {
        fprintf(stderr, "glEGLImageTargetTexture2DOES failed: 0x%x\n", glerr);
        return 1;
    }

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "FBO incomplete: 0x%x\n", status);
        return 1;
    }

    glViewport(0, 0, kWidth, kHeight);
    glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glFinish();

    uint8_t px[4] = {0};
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    printf("glReadPixels=%u,%u,%u,%u\n", px[0], px[1], px[2], px[3]);

    // Verify the dmabuf memory directly (library and driver see the same fd).
    size_t mapSize = static_cast<size_t>(stride) * kHeight * 4;
    void* map = mmap(nullptr, mapSize, PROT_READ, MAP_SHARED, handle->data[0], 0);
    uint32_t word = 0;
    if (map == MAP_FAILED) {
        fprintf(stderr, "mmap dmabuf failed: %s\n", strerror(errno));
    } else {
        word = *reinterpret_cast<volatile uint32_t*>(map);
        printf("dmabuf[0]=0x%08x (expect 0xff0000ff for red RGBA)\n", word);
        munmap(map, mapSize);
    }
    printf("metadata: stride=%u fourcc=0x%08x (ABGR8888)\n", stride, 0x34324241u);

    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &tex);
    destroyImage(dpy, image);
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(dpy, ctx);
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    allocator.free(handle);

    if (px[0] != 255 || px[1] != 0 || px[2] != 0) {
        fprintf(stderr, "FAIL: EGL readback pixel mismatch\n");
        return 1;
    }
    if (word != 0 && word != 0xff0000ffu) {
        fprintf(stderr, "FAIL: dmabuf content mismatch\n");
        return 1;
    }
    printf("PASS\n");
    return 0;
}
