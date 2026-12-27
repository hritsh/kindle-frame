#include "eink.h"
#include "fbink.h"

#include <stdlib.h>
#include <string.h>

// Base config shared by all draws. no_refresh keeps fill_rect from triggering
// its own refresh, so we stay in full control of when the panel updates.
static FBInkConfig g_cfg;

bool eink_init(eink_t *e)
{
	memset(&g_cfg, 0, sizeof(g_cfg));
	g_cfg.no_refresh = true;
	g_cfg.fontmult = 2;  // denser labels for the frame UI; sticks after init

	e->fbfd = fbink_open();
	if (e->fbfd < 0)
		return false;
	if (fbink_init(e->fbfd, &g_cfg) < 0)
		return false;

	FBInkState st;
	memset(&st, 0, sizeof(st));
	fbink_get_state(&g_cfg, &st);
	e->w = st.screen_width;
	e->h = st.screen_height;
	e->font_w = st.font_w;
	e->font_h = st.font_h;
	return true;
}

void eink_close(eink_t *e)
{
	if (e->fbfd >= 0)
		fbink_close(e->fbfd);
	e->fbfd = -1;
}

void eink_pixel(eink_t *e, int x, int y, uint8_t gray)
{
	if (x < 0 || y < 0 || (uint32_t) x >= e->w || (uint32_t) y >= e->h)
		return;
	// NOTE: convenient but re-packs the pixel on every call. If stroke latency
	// becomes a problem, switch to fbink_get_fb_pointer() + a direct blit.
	fbink_put_pixel_gray(e->fbfd, (uint16_t) x, (uint16_t) y, gray);
}

void eink_fill(eink_t *e, int x, int y, int w, int h, uint8_t gray)
{
	FBInkRect r = { (unsigned short) x, (unsigned short) y,
			(unsigned short) w, (unsigned short) h };
	fbink_fill_rect_gray(e->fbfd, &g_cfg, &r, false, gray);
}

void eink_blit(eink_t *e, const uint8_t *frame, int fw, int x, int y, int w, int h)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if ((uint32_t) (x + w) > e->w) w = (int) e->w - x;
	if ((uint32_t) (y + h) > e->h) h = (int) e->h - y;
	for (int yy = y; yy < y + h; ++yy) {
		const uint8_t *row = frame + (size_t) yy * fw;
		for (int xx = x; xx < x + w; ++xx)
			fbink_put_pixel_gray(e->fbfd, (uint16_t) xx, (uint16_t) yy, row[xx]);
	}
}

void eink_flush(eink_t *e, int x, int y, int w, int h, bool fast)
{
	FBInkConfig c = g_cfg;
	c.wfm_mode = fast ? WFM_A2 : WFM_GC16;
	// fbink_refresh args are (fd, top, left, width, height, cfg).
	fbink_refresh(e->fbfd, (uint32_t) y, (uint32_t) x,
		      (uint32_t) w, (uint32_t) h, &c);
}

void eink_flush_flash(eink_t *e)
{
	FBInkConfig c = g_cfg;
	c.wfm_mode = WFM_GC16;
	c.is_flashing = true;
	fbink_refresh(e->fbfd, 0, 0, e->w, e->h, &c);
}

void eink_text(eink_t *e, int x, int y, const char *s)
{
	FBInkConfig c = g_cfg;
	c.is_bgless = true;  // overlay: only the glyph pixels, transparent cell bg
	c.hoffset = (short) x;  // with row/col 0, offsets are absolute pixel coords
	c.voffset = (short) y;
	fbink_print(e->fbfd, s, &c);
}

// White glyphs (for drawing over a black-filled cell).
void eink_text_inv(eink_t *e, int x, int y, const char *s)
{
	FBInkConfig c = g_cfg;
	c.is_bgless = true;
	c.is_inverted = true;  // flips the ink to white
	c.hoffset = (short) x;
	c.voffset = (short) y;
	fbink_print(e->fbfd, s, &c);
}

uint8_t *eink_capture(eink_t *e)
{
	uint8_t *buf = malloc((size_t) e->w * e->h);
	if (!buf)
		return NULL;
	for (uint32_t y = 0; y < e->h; ++y)
		for (uint32_t x = 0; x < e->w; ++x) {
			uint8_t r, g, b, a;
			fbink_get_pixel(e->fbfd, (uint16_t) x, (uint16_t) y, &r, &g, &b, &a);
			buf[(size_t) y * e->w + x] = r;  // grayscale: r == g == b
		}
	return buf;
}
