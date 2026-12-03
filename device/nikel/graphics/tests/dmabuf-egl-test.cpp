/*
 * dmabuf -> EGLImage -> FBO test for the Mesa Panfrost Android vendor EGL.
 *
 * Allocates a linear RGBA dmabuf from /dev/dma_heap/system, wraps it in the
 * gralloc handle layout (numFds=1, data[0]=fd, width/height/stride/format),
 * creates an EGLImage with EGL_NATIVE_BUFFER_ANDROID, binds it to an FBO,
 * clears it through Panfrost and reads the pixel back both with glReadPixels
 * and from the dmabuf mapping.
 *
 * Build/run with the vendor bundle:
 *   LD_LIBRARY_PATH=.../lib64/egl ./dmabuf-egl-test
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <cutils/native_handle.h>
#include <system/window.h>

#include <errno.h>
#include <fcntl.h>
#include <linux/dma-heap.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define W 64
#define H 64

int main(void)
{
	struct dma_heap_allocation_data req = {
		.len = W * H * 4,
		.fd_flags = O_RDWR | O_CLOEXEC,
		.heap_flags = 0,
	};
	EGLDisplay dpy;
	EGLConfig cfg;
	EGLint n = 0;
	EGLSurface surf;
	EGLContext ctx;
	EGLint cfg_attr[] = {
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
		EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
		EGL_ALPHA_SIZE, 8, EGL_NONE
	};
	EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLint surf_attr[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE };
	PFNEGLCREATEIMAGEKHRPROC create_image;
	PFNGLEGLIMAGETARGETTEXTURE2DOESPROC image_target_texture;
	EGLImageKHR img;
	GLuint tex, fbo;
	GLubyte px[4] = { 0 };
	native_handle_t *nh;
	ANativeWindowBuffer buf;
	void *map;
	int heap, fd, ret;

	heap = open("/dev/dma_heap/system", O_RDONLY);
	if (heap < 0) {
		fprintf(stderr, "open dma_heap: %s\n", strerror(errno));
		return 1;
	}
	if (ioctl(heap, DMA_HEAP_IOCTL_ALLOC, &req) < 0) {
		fprintf(stderr, "DMA_HEAP_IOCTL_ALLOC: %s\n", strerror(errno));
		return 1;
	}
	close(heap);
	fd = req.fd;

	map = mmap(NULL, W * H * 4, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) {
		fprintf(stderr, "mmap dmabuf: %s\n", strerror(errno));
		return 1;
	}
	memset(map, 0, W * H * 4);

	nh = (native_handle_t *)malloc(sizeof(native_handle_t) + sizeof(int));
	if (!nh)
		return 1;
	nh->version = sizeof(native_handle_t);
	nh->numFds = 1;
	nh->numInts = 0;
	nh->data[0] = fd;

	buf.width = W;
	buf.height = H;
	buf.stride = W;
	buf.format = 1; /* HAL_PIXEL_FORMAT_RGBA_8888 */
	buf.usage = 0;
	buf.handle = nh;

	dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, NULL, NULL)) {
		fprintf(stderr, "EGL display/init failed: 0x%x\n", eglGetError());
		return 1;
	}
	printf("EGL vendor=%s version=%s\n",
	       eglQueryString(dpy, EGL_VENDOR),
	       eglQueryString(dpy, EGL_VERSION));
	printf("EGL extensions: %s\n", eglQueryString(dpy, EGL_EXTENSIONS));

	if (!eglChooseConfig(dpy, cfg_attr, &cfg, 1, &n) || !n ||
	    !eglBindAPI(EGL_OPENGL_ES_API)) {
		fprintf(stderr, "EGL config/API failed: 0x%x\n", eglGetError());
		return 1;
	}
	surf = eglCreatePbufferSurface(dpy, cfg, surf_attr);
	ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT ||
	    !eglMakeCurrent(dpy, surf, surf, ctx)) {
		fprintf(stderr, "EGL surface/context failed: 0x%x\n", eglGetError());
		return 1;
	}

	create_image = (PFNEGLCREATEIMAGEKHRPROC)eglGetProcAddress("eglCreateImageKHR");
	image_target_texture = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)
		eglGetProcAddress("glEGLImageTargetTexture2DOES");
	if (!create_image || !image_target_texture) {
		fprintf(stderr, "missing EGL image entry points\n");
		return 1;
	}

	img = create_image(dpy, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID,
			   (EGLClientBuffer)&buf, NULL);
	if (img == EGL_NO_IMAGE_KHR) {
		fprintf(stderr, "eglCreateImageKHR(native buffer) failed: 0x%x\n",
			eglGetError());
		return 1;
	}
	printf("EGLImage created\n");

	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	image_target_texture(GL_TEXTURE_2D, img);
	if (glGetError() != GL_NO_ERROR) {
		fprintf(stderr, "glEGLImageTargetTexture2DOES failed\n");
		return 1;
	}
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			       GL_TEXTURE_2D, tex, 0);
	ret = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (ret != GL_FRAMEBUFFER_COMPLETE) {
		fprintf(stderr, "FBO incomplete: 0x%x\n", ret);
		return 1;
	}
	glViewport(0, 0, W, H);
	glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glFinish();
	glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("glReadPixels=%u,%u,%u,%u\n", px[0], px[1], px[2], px[3]);

	{
		uint32_t v = *(volatile uint32_t *)map;
		printf("dmabuf[0]=0x%08x\n", v);
	}

	eglDestroyImage(dpy, img);
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(1, &tex);
	eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	eglDestroyContext(dpy, ctx);
	eglDestroySurface(dpy, surf);
	eglTerminate(dpy);
	munmap(map, W * H * 4);
	close(fd);
	free(nh);

	if (px[0] != 0 || px[1] != 255 || px[2] != 0) {
		fprintf(stderr, "pixel mismatch\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
