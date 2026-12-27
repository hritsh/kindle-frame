#include "img.h"
#include "exif.h"
#include "font8x8/font8x8_basic.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_ONLY_TGA
#define STBI_NO_STDIO_MACROS
#include "stb_image.h"

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"

static inline int clampi(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

// --- brightness / contrast, in place over a w*h gray buffer ---
static void adjust_bc(uint8_t *b, int n, int brightness, int contrast)
{
	if (brightness == 0 && contrast == 0)
		return;
	// contrast factor per the classic (259*(C+255))/(255*(259-C)) formula,
	// with C mapped from -100..100 onto roughly -255..255.
	double C = contrast * 2.55;
	double f = (259.0 * (C + 255.0)) / (255.0 * (259.0 - C));
	double add = brightness * 1.28;  // -128..128
	for (int i = 0; i < n; ++i) {
		double v = f * ((double) b[i] - 128.0) + 128.0 + add;
		b[i] = (uint8_t) clampi((int) lround(v), 0, 255);
	}
}

// --- Sobel edge sketch: replace buf with white paper + dark edges ---
static void sketch(uint8_t *buf, int w, int h)
{
	uint8_t *src = malloc((size_t) w * h);
	if (!src)
		return;
	memcpy(src, buf, (size_t) w * h);
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			int x0 = x > 0 ? x - 1 : 0, x1 = x < w - 1 ? x + 1 : w - 1;
			int y0 = y > 0 ? y - 1 : 0, y1 = y < h - 1 ? y + 1 : h - 1;
#define S(px, py) src[(size_t) (py) * w + (px)]
			int gx = S(x1, y0) + 2 * S(x1, y) + S(x1, y1) -
				 S(x0, y0) - 2 * S(x0, y) - S(x0, y1);
			int gy = S(x0, y1) + 2 * S(x, y1) + S(x1, y1) -
				 S(x0, y0) - 2 * S(x, y0) - S(x1, y0);
#undef S
			// Amplify so edges read as bold dark outlines, not faint gray.
			int mag = (int) lround(sqrt((double) (gx * gx + gy * gy)) * 2.6);
			buf[(size_t) y * w + x] = (uint8_t) clampi(255 - mag, 0, 255);
		}
	}
	free(src);
}

// Blocky mosaic: average each B x B cell and flood it back.
static void pixelate(uint8_t *buf, int w, int h, int B)
{
	for (int by = 0; by < h; by += B)
		for (int bx = 0; bx < w; bx += B) {
			int x1 = bx + B < w ? bx + B : w;
			int y1 = by + B < h ? by + B : h;
			long sum = 0;
			int cnt = 0;
			for (int y = by; y < y1; ++y)
				for (int x = bx; x < x1; ++x) { sum += buf[(size_t) y * w + x]; ++cnt; }
			uint8_t avg = (uint8_t) (sum / (cnt ? cnt : 1));
			for (int y = by; y < y1; ++y)
				for (int x = bx; x < x1; ++x) buf[(size_t) y * w + x] = avg;
		}
}

// Halftone: white paper, a black dot per C x C cell sized by cell darkness.
static void dotmatrix(uint8_t *buf, int w, int h, int C)
{
	uint8_t *src = malloc((size_t) w * h);
	if (!src)
		return;
	memcpy(src, buf, (size_t) w * h);
	memset(buf, PAPER, (size_t) w * h);
	double rmax = C * 0.62;  // max dot radius (slightly overlaps cell)
	for (int cy = 0; cy < h; cy += C)
		for (int cx = 0; cx < w; cx += C) {
			int x1 = cx + C < w ? cx + C : w;
			int y1 = cy + C < h ? cy + C : h;
			long sum = 0;
			int cnt = 0;
			for (int y = cy; y < y1; ++y)
				for (int x = cx; x < x1; ++x) { sum += src[(size_t) y * w + x]; ++cnt; }
			double dark = 1.0 - (double) (sum / (cnt ? cnt : 1)) / 255.0;
			double r = rmax * sqrt(dark);   // area ~ darkness
			double ccx = cx + C / 2.0, ccy = cy + C / 2.0;
			int r2 = (int) (r * r + 0.5);
			for (int y = cy; y < y1; ++y)
				for (int x = cx; x < x1; ++x) {
					double dx = x - ccx, dy = y - ccy;
					if (dx * dx + dy * dy <= r2)
						buf[(size_t) y * w + x] = INK;
				}
		}
	free(src);
}

static void apply_render(uint8_t *buf, int w, int h, int mode)
{
	int n = w * h;
	int cell = (w > h ? h : w) / 150;  // ~150 dots/pixels across the short side
	if (cell < 4) cell = 4;
	switch (mode) {
	case REND_SKETCH:
		sketch(buf, w, h);
		break;
	case REND_DOTMATRIX:
		dotmatrix(buf, w, h, cell);
		break;
	case REND_PIXELS:
		pixelate(buf, w, h, cell);
		break;
	case REND_DUOTONE:
		adjust_bc(buf, n, 0, 80);  // hard contrast, then quantized to 2 shades
		break;
	default:  // NORMAL, POSTER (handled via shade count)
		break;
	}
}

static const int BAYER8[8][8] = {
	{  0, 32,  8, 40,  2, 34, 10, 42 }, { 48, 16, 56, 24, 50, 18, 58, 26 },
	{ 12, 44,  4, 36, 14, 46,  6, 38 }, { 60, 28, 52, 20, 62, 30, 54, 22 },
	{  3, 35, 11, 43,  1, 33,  9, 41 }, { 51, 19, 59, 27, 49, 17, 57, 25 },
	{ 15, 47,  7, 39, 13, 45,  5, 37 }, { 63, 31, 55, 23, 61, 29, 53, 21 },
};

static inline uint8_t nearest_level(int v, int levels)
{
	int step = 255 / (levels - 1);
	int q = (v + step / 2) / step;
	if (q > levels - 1)
		q = levels - 1;
	return (uint8_t) (q * step);
}

// Quantize to `levels` gray steps with the chosen dithering.
static void quantize(uint8_t *buf, int w, int h, int levels, int dither)
{
	if (levels < 2)
		levels = 2;
	int n = w * h;
	if (dither == DITHER_ORDERED) {
		int step = 255 / (levels - 1);
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x) {
				int t = (BAYER8[y & 7][x & 7] - 32) * step / 64;
				int v = clampi(buf[(size_t) y * w + x] + t, 0, 255);
				buf[(size_t) y * w + x] = nearest_level(v, levels);
			}
	} else if (dither == DITHER_FS) {
		int *e = calloc((size_t) n, sizeof(int));  // error scratch
		if (!e) {
			for (int i = 0; i < n; ++i)
				buf[i] = nearest_level(buf[i], levels);
			return;
		}
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x) {
				int i = y * w + x;
				int old = clampi(buf[i] + e[i], 0, 255);
				int nv = nearest_level(old, levels);
				int err = old - nv;
				buf[i] = (uint8_t) nv;
				if (x + 1 < w)          e[i + 1]         += err * 7 / 16;
				if (y + 1 < h) {
					if (x > 0)      e[i + w - 1]     += err * 3 / 16;
					e[i + w] += err * 5 / 16;
					if (x + 1 < w)  e[i + w + 1]     += err * 1 / 16;
				}
			}
		free(e);
	} else {  // DITHER_OFF
		for (int i = 0; i < n; ++i)
			buf[i] = nearest_level(buf[i], levels);
	}
}

// --- source rotation by 0/90/180/270; returns a new malloc'd buffer ---
static uint8_t *rotate_src(const uint8_t *src, int w, int h, int deg,
			   int *ow, int *oh)
{
	if (deg == 0) {
		uint8_t *d = malloc((size_t) w * h);
		if (d) memcpy(d, src, (size_t) w * h);
		*ow = w; *oh = h;
		return d;
	}
	int nw = (deg == 180) ? w : h;
	int nh = (deg == 180) ? h : w;
	uint8_t *d = malloc((size_t) nw * nh);
	if (!d)
		return NULL;
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x) {
			uint8_t v = src[(size_t) y * w + x];
			int dx, dy;
			if (deg == 90)       { dx = h - 1 - y; dy = x; }
			else if (deg == 180) { dx = w - 1 - x; dy = h - 1 - y; }
			else                 { dx = y;         dy = w - 1 - x; }  // 270
			d[(size_t) dy * nw + dx] = v;
		}
	*ow = nw; *oh = nh;
	return d;
}

// --- tiny font8x8 renderer straight into the grayscale buffer ---
static void buf_glyph(uint8_t *b, int W, int H, int x, int y, int sc,
		      unsigned char ch, uint8_t v)
{
	if (ch >= 128)
		return;
	const unsigned char *g = font8x8_basic[ch];
	for (int gy = 0; gy < 8; ++gy)
		for (int gx = 0; gx < 8; ++gx)
			if (g[gy] & (1 << gx))
				for (int sy = 0; sy < sc; ++sy)
					for (int sx = 0; sx < sc; ++sx) {
						int px = x + gx * sc + sx, py = y + gy * sc + sy;
						if (px >= 0 && py >= 0 && px < W && py < H)
							b[(size_t) py * W + px] = v;
					}
}

// Draw a string with a white halo so it stays legible over any photo.
static void buf_text(uint8_t *b, int W, int H, int x, int y, int sc, const char *s)
{
	int ho = sc;  // halo offset
	for (const char *p = s; *p; ++p, x += 8 * sc) {
		for (int dy = -ho; dy <= ho; dy += ho)
			for (int dx = -ho; dx <= ho; dx += ho)
				if (dx || dy)
					buf_glyph(b, W, H, x + dx, y + dy, sc, (unsigned char) *p, PAPER);
	}
}
static void buf_text_ink(uint8_t *b, int W, int H, int x, int y, int sc, const char *s)
{
	for (const char *p = s; *p; ++p, x += 8 * sc)
		buf_glyph(b, W, H, x, y, sc, (unsigned char) *p, INK);
}

bool img_render(const char *path, const config_t *cfg,
		uint8_t *out, int W, int H, img_info_t *info)
{
	// Read EXIF up front: its Orientation tag tells us how to display upright
	// (phone photos store sideways pixels), and we want its capture time.
	char dt[32] = { 0 };
	int exif_deg = 0;
	exif_read(path, dt, sizeof(dt), &exif_deg);

	int sw, sh, sn;
	uint8_t *raw = stbi_load(path, &sw, &sh, &sn, 1);  // force 1-ch grayscale
	if (!raw)
		return false;

	int rw, rh;
	int rot = (cfg->rotate + exif_deg) % 360;  // EXIF correction + user rotate
	uint8_t *src = rotate_src(raw, sw, sh, rot, &rw, &rh);
	stbi_image_free(raw);
	if (!src)
		return false;

	// Decide the source crop rect and the destination rect on the W*H canvas.
	int cx = 0, cy = 0, cw = rw, ch = rh;   // source crop
	int dw = W, dh = H, ox = 0, oy = 0;     // dest rect
	if (cfg->fit == FIT_FIT) {
		double s = fmin((double) W / rw, (double) H / rh);
		dw = (int) (rw * s + 0.5);
		dh = (int) (rh * s + 0.5);
		if (dw < 1) dw = 1;
		if (dh < 1) dh = 1;
		ox = (W - dw) / 2;
		oy = (H - dh) / 2;
	} else if (cfg->fit == FIT_FILL) {
		// crop the source to the screen aspect, then scale to full screen
		double ar_screen = (double) W / H, ar_img = (double) rw / rh;
		if (ar_img > ar_screen) {           // too wide -> crop sides
			cw = (int) (rh * ar_screen + 0.5);
			cx = (rw - cw) / 2;
		} else {                            // too tall -> crop top/bottom
			ch = (int) (rw / ar_screen + 0.5);
			cy = (rh - ch) / 2;
		}
	}
	// FIT_STRETCH: full source -> full screen (defaults already set).

	uint8_t *work = malloc((size_t) dw * dh);
	if (!work) { free(src); return false; }
	stbir_resize_uint8_linear(src + (size_t) cy * rw + cx, cw, ch, rw,
				  work, dw, dh, dw, (stbir_pixel_layout) STBIR_1CHANNEL);
	free(src);

	int npx = dw * dh;
	adjust_bc(work, npx, cfg->brightness, cfg->contrast);
	apply_render(work, dw, dh, cfg->render);

	// Shades + dithering are derived from the render mode: crisp modes get no
	// dither, continuous-tone modes get Floyd-Steinberg for smooth gradients.
	int shades = cfg->shades;
	int dither = DITHER_FS;
	switch (cfg->render) {
	case REND_POSTER:    if (shades > 4) shades = 4; dither = DITHER_OFF; break;
	case REND_SKETCH:
	case REND_DOTMATRIX:
	case REND_DUOTONE:   shades = 2;  dither = DITHER_OFF; break;
	case REND_PIXELS:    dither = DITHER_OFF; break;
	default:             break;
	}
	quantize(work, dw, dh, shades, dither);

	// Composite onto a white canvas.
	memset(out, PAPER, (size_t) W * H);
	for (int y = 0; y < dh; ++y) {
		int dy = oy + y;
		if (dy < 0 || dy >= H)
			continue;
		for (int x = 0; x < dw; ++x) {
			int dx = ox + x;
			if (dx < 0 || dx >= W)
				continue;
			out[(size_t) dy * W + dx] = work[(size_t) y * dw + x];
		}
	}
	free(work);

	// Capture info + digicam-style timestamp baked into the bottom-right.
	// Prefer the EXIF capture time (read above); fall back to the file's date.
	bool has_dt = dt[0] != 0;
	if (!has_dt) {
		struct stat st;
		if (stat(path, &st) == 0) {
			struct tm *tm = localtime(&st.st_mtime);
			if (tm && strftime(dt, sizeof(dt), "%Y-%m-%d %H:%M", tm) > 0)
				has_dt = true;
		}
	}
	if (info) {
		info->src_w = rw;
		info->src_h = rh;
		info->portrait = rh > rw;
		info->has_dt = has_dt;
		snprintf(info->dt, sizeof(info->dt), "%s", has_dt ? dt : "");
	}
	if (has_dt && cfg->stamp) {
		int sc = 3, tw = (int) strlen(dt) * 8 * sc;
		int tx = W - tw - 28, ty = H - 8 * sc - 28;
		buf_text(out, W, H, tx, ty, sc, dt);       // white halo
		buf_text_ink(out, W, H, tx, ty, sc, dt);   // black glyphs
	}
	return true;
}
