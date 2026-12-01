// SPDX-License-Identifier: GPL-2.0-only
/*
 * Minimal offscreen GLES2 renderer test for a software (or any) EGL driver.
 *
 * Creates a surfaceless EGL pbuffer, draws a green triangle over a blue
 * clear with a compiled vertex/fragment shader, reads the image back and
 * checks the centre pixel is green and a corner is blue.  Unlike gpu-gles
 * this does not require the Mali-T880 renderer or a thermal zone, so it can
 * be used with Mesa softpipe/llvmpipe.
 *
 * Options:
 *   --size N     image edge in pixels (default 64)
 *   --ppm FILE   write the rendered image as binary PPM (P6) for inspection
 *
 * Exit: 0 pixels correct, 1 wrong pixels or a GL error, 3 setup failure.
 */

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *vs_src =
	"attribute vec2 pos;\n"
	"void main() { gl_Position = vec4(pos, 0.0, 1.0); }\n";
static const char *fs_src =
	"precision mediump float;\n"
	"uniform vec4 color;\n"
	"void main() { gl_FragColor = color; }\n";

static GLuint compile(GLenum type, const char *src)
{
	GLuint s = glCreateShader(type);
	GLint ok = 0;
	char log[512] = "";

	glShaderSource(s, 1, &src, NULL);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		glGetShaderInfoLog(s, sizeof(log), NULL, log);
		fprintf(stderr, "shader: %s\n", log);
		exit(3);
	}
	return s;
}

static void write_ppm(const char *path, const GLubyte *px, int size)
{
	FILE *f = fopen(path, "wb");
	int y;

	if (!f) {
		perror(path);
		return;
	}
	fprintf(f, "P6\n%d %d\n255\n", size, size);
	/* GL rows are bottom-up; flip for a top-down PPM. */
	for (y = size - 1; y >= 0; y--)
		fwrite(px + y * size * 4, 1, (size_t)size * 3, f);
	fclose(f);
}

int main(int argc, char **argv)
{
	static const EGLint cfg_attr[] = {
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE
	};
	static const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	static const GLfloat tri[] = { -0.8f, -0.8f, 0.8f, -0.8f, 0.0f, 0.8f };
	int size = 64, i;
	const char *ppm = NULL;
	EGLint sur_attr[8];
	PFNEGLGETPLATFORMDISPLAYEXTPROC get_display;
	EGLConfig cfg;
	EGLDisplay d;
	EGLSurface surf;
	EGLContext ctx;
	GLuint prog;
	GLint color, n = 0;
	GLubyte *px;

	for (i = 1; i + 1 < argc; i += 2) {
		if (!strcmp(argv[i], "--size"))
			size = atoi(argv[i + 1]);
		else if (!strcmp(argv[i], "--ppm"))
			ppm = argv[i + 1];
	}
	if (size < 8 || size > 4096) {
		fprintf(stderr, "size must be 8..4096\n");
		return 3;
	}

	get_display = (PFNEGLGETPLATFORMDISPLAYEXTPROC)
		eglGetProcAddress("eglGetPlatformDisplayEXT");
	d = EGL_NO_DISPLAY;
	if (get_display)
		d = get_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
	if (d == EGL_NO_DISPLAY)
		d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (d == EGL_NO_DISPLAY || !eglInitialize(d, NULL, NULL)) {
		fprintf(stderr, "eglInitialize failed: %#x\n", eglGetError());
		return 3;
	}
	if (!eglChooseConfig(d, cfg_attr, &cfg, 1, &n) || !n ||
	    !eglBindAPI(EGL_OPENGL_ES_API)) {
		fprintf(stderr, "EGL config failed: %#x\n", eglGetError());
		return 3;
	}

	sur_attr[0] = EGL_WIDTH;  sur_attr[1] = size;
	sur_attr[2] = EGL_HEIGHT; sur_attr[3] = size;
	sur_attr[4] = EGL_NONE;
	surf = eglCreatePbufferSurface(d, cfg, sur_attr);
	ctx = eglCreateContext(d, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT ||
	    !eglMakeCurrent(d, surf, surf, ctx)) {
		fprintf(stderr, "EGL context failed: %#x\n", eglGetError());
		return 3;
	}

	printf("renderer=%s\nversion=%s\nvendor=%s\n",
	       glGetString(GL_RENDERER), glGetString(GL_VERSION),
	       glGetString(GL_VENDOR));

	prog = glCreateProgram();
	glAttachShader(prog, compile(GL_VERTEX_SHADER, vs_src));
	glAttachShader(prog, compile(GL_FRAGMENT_SHADER, fs_src));
	glBindAttribLocation(prog, 0, "pos");
	glLinkProgram(prog);
	glUseProgram(prog);
	color = glGetUniformLocation(prog, "color");
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, tri);
	glEnableVertexAttribArray(0);
	glViewport(0, 0, size, size);

	glClearColor(0.0f, 0.0f, 1.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glUniform4f(color, 0.0f, 1.0f, 0.0f, 1.0f);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glFinish();
	if (glGetError() != GL_NO_ERROR) {
		fprintf(stderr, "GL error during draw\n");
		return 1;
	}

	px = calloc((size_t)size * size, 4);
	if (!px)
		return 3;
	glReadPixels(0, 0, size, size, GL_RGBA, GL_UNSIGNED_BYTE, px);

	{
		const GLubyte *mid = px + ((size_t)(size / 2) * size + size / 2) * 4;
		const GLubyte *corner = px;

		printf("mid=%d,%d,%d,%d corner=%d,%d,%d,%d\n",
		       mid[0], mid[1], mid[2], mid[3],
		       corner[0], corner[1], corner[2], corner[3]);
		if (ppm)
			write_ppm(ppm, px, size);

		/* Centre should be the green triangle, corner the blue clear. */
		if (mid[1] < 200 || mid[0] > 60 || mid[2] > 60 ||
		    corner[2] < 200 || corner[0] > 60 || corner[1] > 60) {
			fprintf(stderr, "wrong pixels\n");
			return 1;
		}
	}

	printf("PASS %dx%d\n", size, size);
	free(px);
	return 0;
}
