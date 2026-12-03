// SPDX-License-Identifier: GPL-2.0-only
/*
 * softui - a small interactive UI drawn with Mesa softpipe and presented
 * directly on /dev/fb0.  No SurfaceFlinger, no GPU, no Android framework.
 *
 * Features: textured 5x7 font, home screen with a live clock and app grid,
 * a second app screen with animated toggles, touch input from the MT
 * touchscreen, crossfade transitions, tap ripples and an FPS readout.
 *
 * Options:
 *   --frames N   stop after N frames (default 0 = run until killed)
 *   --fps N      frame-rate cap (default 30)
 *   --fb PATH    framebuffer (default /dev/fb0)
 *   --touch PATH touch device (default /dev/input/event0; "none" disables)
 *
 * Exit: 0 ok, 3 setup failure.
 */

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

#include "font5x7.h"

#define W 1080
#define H 1920
#define CELL 8
#define ATLAS_COLS 16

/* ------------------------------------------------------------- geometry */

struct s_vtx { float x, y, r, g, b, a; };
struct t_vtx { float x, y, u, v, r, g, b, a; };

static struct s_vtx *sv;
static struct t_vtx *tv;
static int nshape, ntext, scap, tcap;
static float g_alpha = 1.0f;
static float g_push_alpha = 1.0f; /* extra multiplier for one element */
static const char *renderer_label = "SOFTWARE";

static int atlas_w, atlas_h;
static GLuint atlas_tex;

static void *xgrow(void *p, int *cap, int need, size_t sz)
{
	if (need > *cap) {
		while (*cap < need)
			*cap = *cap ? *cap * 2 : 4096;
		p = realloc(p, (size_t)*cap * sz);
		if (!p) { perror("realloc"); exit(3); }
	}
	return p;
}

static void sc(float px, float py, float *x, float *y)
{
	*x = px / (W / 2.0f) - 1.0f;
	*y = 1.0f - py / (H / 2.0f);
}

static void sv_push(float x, float y, float r, float g, float b, float a)
{
	float cx, cy;

	sv = xgrow(sv, &scap, nshape + 1, sizeof(*sv));
	sc(x, y, &cx, &cy);
	sv[nshape++] = (struct s_vtx){ cx, cy, r, g, b, a * g_alpha * g_push_alpha };
}

/* Axis-aligned rectangle in pixel coordinates (top-left origin). */
static void rect(float x, float y, float w, float h, float r, float g, float b, float a)
{
	sv_push(x, y, r, g, b, a);
	sv_push(x + w, y, r, g, b, a);
	sv_push(x, y + h, r, g, b, a);
	sv_push(x + w, y, r, g, b, a);
	sv_push(x + w, y + h, r, g, b, a);
	sv_push(x, y + h, r, g, b, a);
}

static void gradient(float r0, float g0, float b0, float r1, float g1, float b1)
{
	float x0, y0, x1, y1;

	sc(0, 0, &x0, &y0);
	sc(W, H, &x1, &y1);
	sv = xgrow(sv, &scap, nshape + 6, sizeof(*sv));
	sv_push(0, 0, r0, g0, b0, 1);
	sv_push(W, 0, r0, g0, b0, 1);
	sv_push(0, H, r1, g1, b1, 1);
	sv_push(W, 0, r0, g0, b0, 1);
	sv_push(W, H, r1, g1, b1, 1);
	sv_push(0, H, r1, g1, b1, 1);
	(void)x0; (void)y0; (void)x1; (void)y1;
}

/* ---------------------------------------------------------------- text */

static void tv_push(float x, float y, float u, float v, float r, float g, float b, float a)
{
	float cx, cy;

	tv = xgrow(tv, &tcap, ntext + 1, sizeof(*tv));
	sc(x, y, &cx, &cy);
	tv[ntext++] = (struct t_vtx){ cx, cy, u, v, r, g, b, a * g_alpha * g_push_alpha };
}

static void glyph(float x, float y, float s, int gi, float r, float g, float b, float a)
{
	int gx = (gi % ATLAS_COLS) * CELL, gy = (gi / ATLAS_COLS) * CELL;
	float u0 = ((float)gx + 0.5f) / atlas_w, v0 = ((float)gy + 0.5f) / atlas_h;
	float u1 = ((float)gx + CELL - 0.5f) / atlas_w;
	float v1 = ((float)gy + CELL - 0.5f) / atlas_h;
	float w = CELL * s, h = CELL * s;

	tv_push(x, y, u0, v0, r, g, b, a);
	tv_push(x + w, y, u1, v0, r, g, b, a);
	tv_push(x, y + h, u0, v1, r, g, b, a);
	tv_push(x + w, y, u1, v0, r, g, b, a);
	tv_push(x + w, y + h, u1, v1, r, g, b, a);
	tv_push(x, y + h, u0, v1, r, g, b, a);
}

static float textw(const char *s, float scale)
{
	return (float)strlen(s) * CELL * scale;
}

static void text(float x, float y, float scale, float r, float g, float b, const char *s)
{
	float cx = x, adv = CELL * scale;

	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;
		if (c >= 'a' && c <= 'z')
			c -= 'a' - 'A';
		if (c < FONT_FIRST || c > FONT_LAST)
			c = ' ';
		glyph(cx, y, scale, c - FONT_FIRST, r, g, b, 1);
		cx += adv;
	}
}

static void textc(float cx, float y, float scale, float r, float g, float b, const char *s)
{
	text(cx - textw(s, scale) / 2.0f, y, scale, r, g, b, s);
}

/* 7-segment big clock. */
static const uint8_t seg_digit[10] = {
	0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f
};

static void seg7(int d, float x, float y, float w, float h, float th,
		 float r, float g, float b)
{
	uint8_t m = seg_digit[d];

	if (m & 0x01) rect(x + th, y, w - 2 * th, th, r, g, b, 1);
	if (m & 0x02) rect(x + w - th, y + th, th, h / 2 - th, r, g, b, 1);
	if (m & 0x04) rect(x + w - th, y + h / 2, th, h / 2 - th, r, g, b, 1);
	if (m & 0x08) rect(x + th, y + h - th, w - 2 * th, th, r, g, b, 1);
	if (m & 0x10) rect(x, y + h / 2, th, h / 2 - th, r, g, b, 1);
	if (m & 0x20) rect(x, y + th, th, h / 2 - th, r, g, b, 1);
	if (m & 0x40) rect(x + th, y + h / 2 - th / 2, w - 2 * th, th, r, g, b, 1);
}

static void clock7(int hh, int mm, float cx, float cy, float dw, float dh, int colon_on)
{
	float th = dw * 0.12f, gap = dw * 0.28f;
	float x = cx - (4 * dw + 2 * gap + 2 * th) / 2;

	seg7(hh / 10, x, cy, dw, dh, th, 1, 1, 1); x += dw + gap;
	seg7(hh % 10, x, cy, dw, dh, th, 1, 1, 1); x += dw + gap;
	rect(x, cy + dh * 0.28f, th, th, 1, 1, 1, colon_on ? 1 : 0.15f);
	rect(x, cy + dh * 0.62f, th, th, 1, 1, 1, colon_on ? 1 : 0.15f);
	x += th + gap;
	seg7(mm / 10, x, cy, dw, dh, th, 1, 1, 1); x += dw + gap;
	seg7(mm % 10, x, cy, dw, dh, th, 1, 1, 1);
}

static void circle(float cx, float cy, float rad, float r, float g, float b, float a)
{
	/* Soft disc from a few concentric squares: cheap on softpipe. */
	int k, layers = 8;
	for (k = layers; k >= 1; k--) {
		float s = rad * k / (float)layers;
		rect(cx - s, cy - s, 2 * s, 2 * s, r, g, b, a * 3.0f / layers);
	}
}

/* --------------------------------------------------------------- state */

struct ripple { float x, y, age; int used; };
static struct ripple ripples[6];

#define NAPP 16
static const char *app_name[NAPP] = {
	"MUSIC", "PHOTOS", "CAMERA", "FILES",
	"CLOCK", "MAPS", "WEB", "MAIL",
	"NOTES", "VIDEO", "STORE", "SETUP",
	"RADIO", "CALC", "GAMES", "ABOUT"
};
static const float app_col[4][3] = {
	{0.20f, 0.65f, 1.00f}, {0.30f, 0.85f, 0.45f},
	{1.00f, 0.55f, 0.25f}, {0.75f, 0.40f, 0.95f},
};

static int app_index;
static int app_target;         /* 0 home, 1 app */
static float app_anim;         /* 0..1 */
static int tog_target[4];
static float tog_anim[4];
static int running = 1;
static int touch_fd = -1;
static int touch_down, touch_x, touch_y;
static int fps_cap = 30;

/* --------------------------------------------------------- hit rects */

static void icon_rect(int i, float *x, float *y, float *w, float *h)
{
	const float pad = 40, gapx = 60, top = 330, gapy = 90;
	float iw = (W - pad * 2 - 3 * gapx) / 4;
	int r = i / 4, c = i % 4;

	*x = pad + c * (iw + gapx);
	*y = top + r * (iw + gapy);
	*w = iw;
	*h = iw;
}

static void back_rect(float *x, float *y, float *w, float *h)
{
	*x = 40; *y = 120; *w = 190; *h = 96;
}

static void row_rect(int k, float *x, float *y, float *w, float *h)
{
	*x = 60; *y = 560 + k * 150; *w = 960; *h = 132;
}

static void toggle_rect(int k, float *x, float *y, float *w, float *h)
{
	float rx, ry, rw, rh;
	row_rect(k, &rx, &ry, &rw, &rh);
	*x = rx + rw - 150; *y = ry + 36; *w = 120; *h = 60;
}

static void add_ripple(float x, float y)
{
	int i;
	for (i = 0; i < 6; i++)
		if (!ripples[i].used) {
			ripples[i] = (struct ripple){ x, y, 0, 1 };
			return;
		}
}

static void on_tap(float x, float y)
{
	fprintf(stderr, "TAP %.0f,%.0f target=%d anim=%.2f\n", x, y, app_target, app_anim);
	add_ripple(x, y);
	if (fabsf(app_anim - app_target) > 0.08f)
		return;

	if (app_target == 0) {
		int i;
		for (i = 0; i < NAPP; i++) {
			float ix, iy, iw, ih;
			icon_rect(i, &ix, &iy, &iw, &ih);
			if (x >= ix && x < ix + iw && y >= iy && y < iy + ih) {
				app_index = i;
				app_target = 1;
				return;
			}
		}
		/* dock icons open the first four apps */
		for (i = 0; i < 4; i++) {
			float dx = 120 + i * ((W - 160 - 80) / 4.0f);
			if (x >= dx && x < dx + 120 && y >= H - 200 && y < H - 80) {
				app_index = i;
				app_target = 1;
				return;
			}
		}
	} else {
		float bx, by, bw, bh;
		int k;
		back_rect(&bx, &by, &bw, &bh);
		if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
			app_target = 0;
			return;
		}
		for (k = 0; k < 4; k++) {
			float rx, ry, rw, rh;
			row_rect(k, &rx, &ry, &rw, &rh);
			if (x >= rx && x < rx + rw && y >= ry && y < ry + rh)
				tog_target[k] = !tog_target[k];
		}
	}
}

/* ---------------------------------------------------------- touch */

static void poll_touch(void)
{
	struct input_event ev[32];
	ssize_t n, i;

	if (touch_fd < 0)
		return;
	n = read(touch_fd, ev, sizeof(ev));
	if (n < 0) {
		if (errno != EAGAIN) {
			static int errs;
			if (errs++ < 8)
				fprintf(stderr, "touch read: %s\n", strerror(errno));
		}
		return;
	}
	if (n == 0)
		return;
	{
		static int shown;
		if (shown < 12) {
			fprintf(stderr, "touch n=%zd evsz=%zu\n", n, sizeof(ev[0]));
			shown++;
		}
	}
	n /= sizeof(ev[0]);
	for (i = 0; i < n; i++) {
		if (ev[i].type == EV_ABS) {
			if (ev[i].code == ABS_MT_POSITION_X || ev[i].code == ABS_X)
				touch_x = ev[i].value;
			else if (ev[i].code == ABS_MT_POSITION_Y || ev[i].code == ABS_Y)
				touch_y = ev[i].value;
			else if (ev[i].code == ABS_MT_TRACKING_ID) {
				if (ev[i].value >= 0)
					touch_down = 1;
				else if (touch_down) {
					on_tap((float)touch_x, (float)touch_y);
					touch_down = 0;
				}
			}
		} else if (ev[i].type == EV_KEY && ev[i].code == BTN_TOUCH) {
			if (ev[i].value)
				touch_down = 1;
			else if (touch_down) {
				on_tap((float)touch_x, (float)touch_y);
				touch_down = 0;
			}
		}
	}
}

/* ----------------------------------------------------------- drawing */

static void status_bar(const struct tm *tm)
{
	char buf[16];

	rect(0, 0, W, 64, 0, 0, 0, 0.28f);
	snprintf(buf, sizeof(buf), "%02d:%02d", tm->tm_hour, tm->tm_min);
	textc(W / 2.0f, 14, 2.0f, 1, 1, 1, buf);
	rect(W - 120, 24, 70, 26, 1, 1, 1, 0.85f);
	rect(W - 114, 30, 40, 14, 0.2f, 0.9f, 0.3f, 1);
	rect(W - 210, 40, 12, 10, 1, 1, 1, 0.9f);
	rect(W - 194, 34, 12, 16, 1, 1, 1, 0.9f);
	rect(W - 178, 28, 12, 22, 1, 1, 1, 0.9f);
}

static void draw_home(const struct tm *tm, int colon)
{
	int i, j;

	gradient(0.06f, 0.10f, 0.24f, 0.20f, 0.07f, 0.30f);
	circle(W * (0.5f + 0.30f * (float)sin(clock() * 0.0000008)),
	       560 + 120 * (float)sin(clock() * 0.0000013), 300,
	       0.35f, 0.55f, 1.0f, 0.10f);

	status_bar(tm);
	clock7(tm->tm_hour, tm->tm_min, W / 2.0f, 150, 62, 120, colon);
	rect(W / 2.0f - 110, 292, 220, 8, 1, 1, 1, 0.35f);

	for (j = 0; j < 4; j++)
		for (i = 0; i < 4; i++) {
			int k = j * 4 + i;
			float x, y, w, h;
			const float *c = app_col[(i + j) % 4];

			icon_rect(k, &x, &y, &w, &h);
			rect(x, y, w, h, c[0], c[1], c[2], 1);
			rect(x + w * 0.28f, y + h * 0.28f, w * 0.44f, h * 0.44f, 1, 1, 1, 0.85f);
			textc(x + w / 2, y + h + 16, 2.0f, 1, 1, 1, app_name[k]);
		}

	rect(80, H - 230, W - 160, 170, 1, 1, 1, 0.12f);
	for (i = 0; i < 4; i++) {
		float dx = 120 + i * ((W - 160 - 80) / 4.0f);
		const float *c = app_col[i];
		rect(dx, H - 190, 120, 120, c[0], c[1], c[2], 1);
		rect(dx + 36, H - 154, 48, 48, 1, 1, 1, 0.8f);
	}

	rect(0, H - 40, W, 40, 0, 0, 0, 0.45f);
	rect(W / 2.0f - 60, H - 22, 120, 6, 1, 1, 1, 0.8f);
}

static void toggle_switch(int k)
{
	float x, y, w, h, t = tog_anim[k];
	float knob, kx;

	toggle_rect(k, &x, &y, &w, &h);
	rect(x, y, w, h, 0.35f + 0.25f * t, 0.35f + 0.5f * t, 0.40f, 1);
	knob = h - 12;
	kx = x + 6 + t * (w - 12 - knob);
	rect(kx, y + 6, knob, knob, 1, 1, 1, 1);
}

static void draw_app(const struct tm *tm)
{
	const float *c = app_col[app_index % 4];
	float bx, by, bw, bh;
	int k;

	gradient(c[0] * 0.25f, c[1] * 0.25f, c[2] * 0.30f,
		 0.05f, 0.05f, 0.10f);
	/* header band */
	rect(0, 0, W, 300, c[0], c[1], c[2], 0.55f);
	status_bar(tm);

	back_rect(&bx, &by, &bw, &bh);
	rect(bx, by, bw, bh, 1, 1, 1, 0.18f);
	textc(bx + bw / 2, by + 24, 3.0f, 1, 1, 1, "BACK");

	text(60, 330, 9.0f, 1, 1, 1, app_name[app_index]);
	text(64, 450, 2.5f, 1, 1, 1, "SOFTWARE RENDER DEMO");

	for (k = 0; k < 4; k++) {
		char label[32];
		float rx, ry, rw, rh;
		row_rect(k, &rx, &ry, &rw, &rh);
		rect(rx, ry, rw, rh, 1, 1, 1, 0.07f);
		rect(rx, ry, 6, rh, c[0], c[1], c[2], 0.9f);
		snprintf(label, sizeof(label), "OPTION %d", k + 1);
		text(rx + 40, ry + 36, 3.5f, 1, 1, 1, label);
		toggle_switch(k);
	}

	textc(W / 2, 1480, 2.5f, 1, 1, 1, "TAP A ROW TO TOGGLE");
	textc(W / 2, 1540, 2.5f, 1, 1, 1, "TAP BACK TO RETURN");

	rect(0, H - 40, W, 40, 0, 0, 0, 0.45f);
	rect(W / 2.0f - 60, H - 22, 120, 6, 1, 1, 1, 0.8f);
}

static void draw_overlay(float fps)
{
	char buf[32];
	int i;

	for (i = 0; i < 6; i++) {
		if (!ripples[i].used)
			continue;
		{
			float r = 30 + ripples[i].age * 300;
			float a = 0.55f * (1 - ripples[i].age / 0.6f);
			if (a < 0) a = 0;
			rect(ripples[i].x - r, ripples[i].y - r, 2 * r, 4, 1, 1, 1, a);
			rect(ripples[i].x - r, ripples[i].y + r - 4, 2 * r, 4, 1, 1, 1, a);
			rect(ripples[i].x - r, ripples[i].y - r, 4, 2 * r, 1, 1, 1, a);
			rect(ripples[i].x + r - 4, ripples[i].y - r, 4, 2 * r, 1, 1, 1, a);
		}
	}
	snprintf(buf, sizeof(buf), "%d FPS", (int)(fps + 0.5f));
	text(24, H - 96, 2.0f, 1, 1, 1, buf);
	text(W - 220, H - 96, 2.0f, 1, 1, 1, renderer_label);
}

/* -------------------------------------------------------------- GL */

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

static const char *vs_shape =
	"attribute vec2 pos; attribute vec4 col; varying vec4 v;\n"
	"void main(){ gl_Position=vec4(pos,0.0,1.0); v=col; }\n";
static const char *fs_shape =
	"precision mediump float; varying vec4 v;\n"
	"void main(){ gl_FragColor=v; }\n";
static const char *vs_text =
	"attribute vec2 pos; attribute vec2 uv; attribute vec4 col;\n"
	"varying vec2 t; varying vec4 v;\n"
	"void main(){ gl_Position=vec4(pos,0.0,1.0); t=uv; v=col; }\n";
static const char *fs_text =
	"precision mediump float; uniform sampler2D tex;\n"
	"varying vec2 t; varying vec4 v;\n"
	"void main(){ gl_FragColor=v*texture2D(tex,t); }\n";

static GLuint p_shape, p_text, vbo_s, vbo_t, u_tex;

static void build_atlas(void)
{
	int glyphs = FONT_LAST - FONT_FIRST + 1;
	int rows = (glyphs + ATLAS_COLS - 1) / ATLAS_COLS;
	uint8_t *px;
	int i, r, c;

	atlas_w = ATLAS_COLS * CELL;
	atlas_h = rows * CELL;
	px = calloc((size_t)atlas_w * atlas_h * 4, 1);
	if (!px) exit(3);
	for (i = 0; i < glyphs; i++) {
		int gx = (i % ATLAS_COLS) * CELL, gy = (i / ATLAS_COLS) * CELL;
		for (r = 0; r < 7; r++) {
			uint8_t bits = font5x7[i][r];
			for (c = 0; c < 5; c++)
				if (bits & (1 << (4 - c))) {
					int o = ((gy + r) * atlas_w + gx + c) * 4;
					px[o] = px[o + 1] = px[o + 2] = px[o + 3] = 255;
				}
		}
	}
	glGenTextures(1, &atlas_tex);
	glBindTexture(GL_TEXTURE_2D, atlas_tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, atlas_w, atlas_h, 0,
		     GL_RGBA, GL_UNSIGNED_BYTE, px);
	free(px);
}

static void flush(void)
{
	if (nshape) {
		glUseProgram(p_shape);
		glBindBuffer(GL_ARRAY_BUFFER, vbo_s);
		glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)nshape * sizeof(*sv),
			     sv, GL_STREAM_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(*sv), (void *)0);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(*sv),
				      (void *)(2 * sizeof(float)));
		glDrawArrays(GL_TRIANGLES, 0, nshape);
		nshape = 0;
	}
	if (ntext) {
		glUseProgram(p_text);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, atlas_tex);
		glUniform1i(u_tex, 0);
		glBindBuffer(GL_ARRAY_BUFFER, vbo_t);
		glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)ntext * sizeof(*tv),
			     tv, GL_STREAM_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(*tv), (void *)0);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(*tv),
				      (void *)(2 * sizeof(float)));
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(*tv),
				      (void *)(4 * sizeof(float)));
		glDrawArrays(GL_TRIANGLES, 0, ntext);
		ntext = 0;
	}
}

static void on_signal(int sig) { (void)sig; running = 0; }

int main(int argc, char **argv)
{
	static const EGLint cfg_attr[] = {
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE
	};
	static const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLint sur_attr[] = { EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE };
	PFNEGLGETPLATFORMDISPLAYEXTPROC get_display;
	EGLConfig cfg;
	EGLDisplay d;
	EGLSurface surf;
	EGLContext ctx;
	GLubyte *rgba;
	uint8_t *fb;
	int fbfd, stride, frames = 0, i, scale = 2, rw, rh;
	const char *fbpath = "/dev/fb0", *touchpath = "/dev/input/event0";
	struct fb_fix_screeninfo fi;
	struct fb_var_screeninfo vi;
	struct timespec prev, now;
	double fps = 0;
	double fps_acc_t = 0;
	int fps_acc_n = 0;

	for (i = 1; i + 1 < argc; i += 2) {
		if (!strcmp(argv[i], "--frames")) frames = atoi(argv[i + 1]);
		else if (!strcmp(argv[i], "--fps")) fps_cap = atoi(argv[i + 1]);
		else if (!strcmp(argv[i], "--fb")) fbpath = argv[i + 1];
		else if (!strcmp(argv[i], "--touch")) touchpath = argv[i + 1];
		else if (!strcmp(argv[i], "--scale")) scale = atoi(argv[i + 1]);
	}
	if (scale < 1 || scale > 4 || (W % scale) || (H % scale)) {
		fprintf(stderr, "scale must divide %d x %d (1..4)\n", W, H);
		return 3;
	}
	rw = W / scale;
	rh = H / scale;
	sur_attr[1] = rw;
	sur_attr[3] = rh;
	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);

	fbfd = open(fbpath, O_RDWR);
	if (fbfd < 0) { perror(fbpath); return 3; }
	if (ioctl(fbfd, FBIOGET_FSCREENINFO, &fi) || ioctl(fbfd, FBIOGET_VSCREENINFO, &vi)) {
		perror("fb ioctl"); return 3;
	}
	stride = fi.line_length;
	fb = mmap(NULL, (size_t)fi.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
	if (fb == MAP_FAILED) { perror("mmap fb"); return 3; }

	if (strcmp(touchpath, "none")) {
		touch_fd = open(touchpath, O_RDONLY | O_NONBLOCK);
		if (touch_fd < 0)
			fprintf(stderr, "touch %s: %s (continuing)\n", touchpath, strerror(errno));
	}

	get_display = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	d = get_display ? get_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL)
			: eglGetDisplay(EGL_DEFAULT_DISPLAY);
	{
		EGLint ncfg = 0;
		if (d == EGL_NO_DISPLAY || !eglInitialize(d, NULL, NULL) ||
		    !eglChooseConfig(d, cfg_attr, &cfg, 1, &ncfg) || !ncfg ||
		    !eglBindAPI(EGL_OPENGL_ES_API)) {
			fprintf(stderr, "EGL setup failed: %#x\n", eglGetError());
			return 3;
		}
	}
	surf = eglCreatePbufferSurface(d, cfg, sur_attr);
	ctx = eglCreateContext(d, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT ||
	    !eglMakeCurrent(d, surf, surf, ctx)) {
		fprintf(stderr, "EGL context failed: %#x\n", eglGetError());
		return 3;
	}

	p_shape = glCreateProgram();
	glAttachShader(p_shape, compile(GL_VERTEX_SHADER, vs_shape));
	glAttachShader(p_shape, compile(GL_FRAGMENT_SHADER, fs_shape));
	glBindAttribLocation(p_shape, 0, "pos");
	glBindAttribLocation(p_shape, 1, "col");
	glLinkProgram(p_shape);

	p_text = glCreateProgram();
	glAttachShader(p_text, compile(GL_VERTEX_SHADER, vs_text));
	glAttachShader(p_text, compile(GL_FRAGMENT_SHADER, fs_text));
	glBindAttribLocation(p_text, 0, "pos");
	glBindAttribLocation(p_text, 1, "uv");
	glBindAttribLocation(p_text, 2, "col");
	glLinkProgram(p_text);
	u_tex = glGetUniformLocation(p_text, "tex");

	glGenBuffers(1, &vbo_s);
	glGenBuffers(1, &vbo_t);
	build_atlas();
	glViewport(0, 0, rw, rh);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	rgba = malloc((size_t)rw * rh * 4);
	if (!rgba) return 3;

	{
		const char *r = (const char *)glGetString(GL_RENDERER);

		if (r && strstr(r, "Panfrost"))
			renderer_label = "PANFROST";
		else if (r && strstr(r, "softpipe"))
			renderer_label = "SOFTPIPE";
	}
	printf("fb %ux%u stride=%d; render %dx%d scale=%d; renderer=%s\n", vi.xres, vi.yres,
	       stride, rw, rh, scale, glGetString(GL_RENDERER));
	fflush(stdout);

	clock_gettime(CLOCK_MONOTONIC, &prev);
	for (i = 0; frames == 0 || i < frames; i++) {
		struct tm tm;
		time_t tt = time(NULL);
		float dt;
		int y;

		clock_gettime(CLOCK_MONOTONIC, &now);
		dt = (now.tv_sec - prev.tv_sec) + (now.tv_nsec - prev.tv_nsec) / 1e9f;
		if (dt < 1e-3f) dt = 1e-3f;
		prev = now;
		fps_acc_t += dt;
		fps_acc_n++;
		if (fps_acc_t >= 0.5) {
			fps = fps_acc_n / fps_acc_t;
			fps_acc_t = 0;
			fps_acc_n = 0;
		}

		localtime_r(&tt, &tm);
		poll_touch();

		/* advance animations */
		app_anim += (app_target - app_anim) * fminf(1.0f, dt * 9.0f);
		{
			int k;
			for (k = 0; k < 4; k++)
				tog_anim[k] += (tog_target[k] - tog_anim[k]) * fminf(1.0f, dt * 12.0f);
			for (k = 0; k < 6; k++)
				if (ripples[k].used && (ripples[k].age += dt) > 0.6f)
					ripples[k].used = 0;
		}

		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);

		g_alpha = 1.0f - app_anim;
		if (g_alpha > 0.001f) {
			draw_home(&tm, (tm.tm_sec & 1) == 0);
			flush();
		}
		g_alpha = app_anim;
		if (g_alpha > 0.001f) {
			draw_app(&tm);
			flush();
		}
		g_alpha = 1.0f;
		draw_overlay((float)fps);
		flush();

		glFinish();
		glReadPixels(0, 0, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
		for (y = 0; y < H; y++) {
			int sy = rh - 1 - y / scale;
			const uint32_t *src = (const uint32_t *)(rgba + (size_t)sy * rw * 4);
			uint32_t *dst = (uint32_t *)(fb + (size_t)y * stride);
			int sx, k;
			for (sx = 0; sx < rw; sx++) {
				uint32_t v = src[sx], o;
				o = (v & 0xFF00FF00u) | ((v & 0x00FF0000u) >> 16) |
				    ((v & 0x000000FFu) << 16);
				for (k = 0; k < scale; k++)
					*dst++ = o;
			}
		}
		if ((i % 20) == 0)
			fprintf(stderr, "frame %d fps %.1f dt %.3f\n", i, fps, dt);
		if (fps_cap > 0) {
			double want = 1.0 / fps_cap;
			struct timespec ts;
			if (dt < want) {
				ts.tv_sec = 0;
				ts.tv_nsec = (long)((want - dt) * 1e9);
				nanosleep(&ts, NULL);
			}
		}
	}
	printf("done\n");
	return 0;
}
