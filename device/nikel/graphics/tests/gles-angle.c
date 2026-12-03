#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <string.h>

#ifndef EGL_PLATFORM_ANGLE_ANGLE
#define EGL_PLATFORM_ANGLE_ANGLE 0x3202
#endif
#ifndef EGL_PLATFORM_ANGLE_TYPE_ANGLE
#define EGL_PLATFORM_ANGLE_TYPE_ANGLE 0x3203
#endif
#ifndef EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE
#define EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE 0x3450
#endif
#ifndef EGL_PLATFORM_ANGLE_DEVICE_TYPE_ANGLE
#define EGL_PLATFORM_ANGLE_DEVICE_TYPE_ANGLE 0x3209
#endif
#ifndef EGL_PLATFORM_ANGLE_DEVICE_TYPE_HARDWARE_ANGLE
#define EGL_PLATFORM_ANGLE_DEVICE_TYPE_HARDWARE_ANGLE 0x320A
#endif
#ifndef EGL_PLATFORM_ANGLE_DEVICE_TYPE_SWIFTSHADER_ANGLE
#define EGL_PLATFORM_ANGLE_DEVICE_TYPE_SWIFTSHADER_ANGLE 0x3487
#endif
#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif

struct trycfg { const char *name; EGLint platform; int vulkan; int devtype; };

static int runOne(const struct trycfg *c)
{
	static const EGLint cfg_attr[] = {
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE
	};
	static const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLint sur_attr[] = { EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE };
	EGLint attrs[8];
	int n = 0;
	PFNEGLGETPLATFORMDISPLAYEXTPROC getd =
		(PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	EGLDisplay d;
	EGLint ncfg = 0;
	EGLConfig cfg;
	EGLSurface s;
	EGLContext ctx;

	if (!getd) { printf("%s: no eglGetPlatformDisplayEXT\n", c->name); return 1; }
	if (c->vulkan) {
		attrs[n++] = EGL_PLATFORM_ANGLE_TYPE_ANGLE;
		attrs[n++] = EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE;
		if (c->devtype) {
			attrs[n++] = EGL_PLATFORM_ANGLE_DEVICE_TYPE_ANGLE;
			attrs[n++] = c->devtype;
		}
	}
	attrs[n++] = EGL_NONE;

	d = getd(c->platform, EGL_DEFAULT_DISPLAY, attrs);
	if (d == EGL_NO_DISPLAY) { printf("%s: no display\n", c->name); return 1; }
	if (!eglInitialize(d, NULL, NULL)) { printf("%s: eglInitialize failed %#x\n", c->name, eglGetError()); return 1; }
	if (!eglChooseConfig(d, cfg_attr, &cfg, 1, &ncfg) || !ncfg) { printf("%s: no config\n", c->name); return 1; }
	if (!eglBindAPI(EGL_OPENGL_ES_API)) { printf("%s: bind api failed\n", c->name); return 1; }
	s = eglCreatePbufferSurface(d, cfg, sur_attr);
	ctx = eglCreateContext(d, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (s == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT || !eglMakeCurrent(d, s, s, ctx)) {
		printf("%s: context failed %#x\n", c->name, eglGetError()); return 1;
	}
	printf("%s: OK renderer=%s version=%s\n", c->name,
	       glGetString(GL_RENDERER), glGetString(GL_VERSION));
	return 0;
}

int main(void)
{
	struct trycfg cfgs[] = {
		{ "surfaceless/vulkan/hw", EGL_PLATFORM_SURFACELESS_MESA, 1, EGL_PLATFORM_ANGLE_DEVICE_TYPE_HARDWARE_ANGLE },
		{ "surfaceless/vulkan/ss", EGL_PLATFORM_SURFACELESS_MESA, 1, EGL_PLATFORM_ANGLE_DEVICE_TYPE_SWIFTSHADER_ANGLE },
		{ "surfaceless/vulkan/def", EGL_PLATFORM_SURFACELESS_MESA, 1, 0 },
		{ "angle/vulkan/hw", EGL_PLATFORM_ANGLE_ANGLE, 1, EGL_PLATFORM_ANGLE_DEVICE_TYPE_HARDWARE_ANGLE },
		{ "surfaceless/plain", EGL_PLATFORM_SURFACELESS_MESA, 0, 0 },
	};
	unsigned i;
	int ok = 0;
	for (i = 0; i < sizeof(cfgs) / sizeof(cfgs[0]); i++)
		if (runOne(&cfgs[i]) == 0)
			ok++;
	printf("configs that initialised: %d\n", ok);
	return ok ? 0 : 1;
}
