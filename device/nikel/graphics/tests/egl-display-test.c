/*
 * Minimal Android EGL display test for the Mesa Panfrost vendor EGL.
 *
 *  - eglGetDisplay(EGL_DEFAULT_DISPLAY) + eglInitialize
 *  - choose a pbuffer config, create a context, clear and read back
 *  - require the renderer string to contain "T880" / "Panfrost"
 *
 * Run once with LD_LIBRARY_PATH pointing at the bundle (standalone driver)
 * and once with the bundle installed under /vendor/lib64/egl and
 * persist.graphics.egl=mt6797 (system EGL loader path).
 */
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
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
	EGLint surf_attr[] = { EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE };
	GLubyte px[4] = { 0, 0, 0, 0 };
	const char *renderer, *version;

	dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (dpy == EGL_NO_DISPLAY) {
		fprintf(stderr, "eglGetDisplay failed: 0x%x\n", eglGetError());
		return 1;
	}
	if (!eglInitialize(dpy, NULL, NULL)) {
		fprintf(stderr, "eglInitialize failed: 0x%x\n", eglGetError());
		return 1;
	}
	printf("EGL vendor=%s version=%s\n",
	       eglQueryString(dpy, EGL_VENDOR),
	       eglQueryString(dpy, EGL_VERSION));

	if (!eglChooseConfig(dpy, cfg_attr, &cfg, 1, &n) || !n) {
		fprintf(stderr, "eglChooseConfig failed: 0x%x\n", eglGetError());
		return 1;
	}
	if (!eglBindAPI(EGL_OPENGL_ES_API)) {
		fprintf(stderr, "eglBindAPI failed: 0x%x\n", eglGetError());
		return 1;
	}
	surf = eglCreatePbufferSurface(dpy, cfg, surf_attr);
	ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT ||
	    !eglMakeCurrent(dpy, surf, surf, ctx)) {
		fprintf(stderr, "EGL surface/context failed: 0x%x\n", eglGetError());
		return 1;
	}

	renderer = (const char *)glGetString(GL_RENDERER);
	version = (const char *)glGetString(GL_VERSION);
	printf("renderer=%s version=%s\n", renderer ? renderer : "(null)",
	       version ? version : "(null)");

	glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glFinish();
	glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("pixel=%u,%u,%u,%u\n", px[0], px[1], px[2], px[3]);

	eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	eglDestroyContext(dpy, ctx);
	eglDestroySurface(dpy, surf);
	eglTerminate(dpy);

	if (!renderer || (!strstr(renderer, "T880") &&
			  !strstr(renderer, "Panfrost"))) {
		fprintf(stderr, "not the Mali-T880 Panfrost renderer\n");
		return 1;
	}
	if (px[0] != 255 || px[1] != 0 || px[2] != 0) {
		fprintf(stderr, "clear pixel mismatch\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
