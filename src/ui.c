#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LABELW 170
#define VALW   150
#define GRAY_SEL 0xC8u   // fill behind a selected/active button

// ---------------------------------------------------------------- geometry ---
rect_t ui_top_rect(const eink_t *e) { return (rect_t){ 0, 0, (int) e->w, TOPBAR_H }; }
rect_t ui_bot_rect(const eink_t *e) { return (rect_t){ 0, (int) e->h - BOTBAR_H, (int) e->w, BOTBAR_H }; }

static rect_t top_icon(const eink_t *e, int i)
{
	int cw = (int) e->w / TOP_ICONS;
	return (rect_t){ i * cw, CAPTION_H, cw, TOPICON_H };
}
static int panel_y0(const eink_t *e) { return (int) e->h - BOTBAR_H; }
static rect_t prow(const eink_t *e, int i)
{
	return (rect_t){ 0, panel_y0(e) + i * PROW_H, (int) e->w, PROW_H };
}
static rect_t style_cell(const eink_t *e, int i)
{
	int cw = (int) e->w / N_STYLE_CELLS;
	return (rect_t){ i * cw, prow(e, 0).y, cw, PROW_H };
}
static rect_t toggle_cell(const eink_t *e, int i)
{
	int cw = (int) e->w / N_TOGGLE_CELLS;
	return (rect_t){ i * cw, prow(e, 4).y, cw, PROW_H };
}
static void slider_track(const eink_t *e, int row, int *x0, int *x1, int *cy)
{
	rect_t r = prow(e, row);
	*x0 = LABELW;
	*x1 = (int) e->w - VALW;
	*cy = r.y + r.h / 2;
}

// -------------------------------------------------------------- primitives ---
static void frame(eink_t *e, rect_t r, int t, uint8_t g)
{
	eink_fill(e, r.x, r.y, r.w, t, g);
	eink_fill(e, r.x, r.y + r.h - t, r.w, t, g);
	eink_fill(e, r.x, r.y, t, r.h, g);
	eink_fill(e, r.x + r.w - t, r.y, t, r.h, g);
}
static void text_center(eink_t *e, rect_t r, int yoff, const char *s)
{
	int tw = (int) strlen(s) * e->font_w;
	int tx = r.x + (r.w - tw) / 2;
	if (tx < r.x + 4) tx = r.x + 4;
	eink_text(e, tx, r.y + yoff, s);
}
static void fdisc(eink_t *e, int cx, int cy, int r, uint8_t g)
{
	for (int dy = -r; dy <= r; ++dy)
		for (int dx = -r; dx <= r; ++dx)
			if (dx * dx + dy * dy <= r * r)
				eink_pixel(e, cx + dx, cy + dy, g);
}
static void ring(eink_t *e, int cx, int cy, int rout, int rin, bool tophalf)
{
	for (int dy = -rout; dy <= rout; ++dy) {
		if (tophalf && dy > 0)
			continue;
		for (int dx = -rout; dx <= rout; ++dx) {
			int d2 = dx * dx + dy * dy;
			if (d2 <= rout * rout && d2 >= rin * rin)
				eink_pixel(e, cx + dx, cy + dy, INK);
		}
	}
}
static int edge(int ax, int ay, int bx, int by, int px, int py)
{
	return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}
static void fill_tri(eink_t *e, int x0, int y0, int x1, int y1, int x2, int y2)
{
	int minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
	int maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
	int miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
	int maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
	for (int y = miny; y <= maxy; ++y)
		for (int x = minx; x <= maxx; ++x) {
			int w0 = edge(x1, y1, x2, y2, x, y);
			int w1 = edge(x2, y2, x0, y0, x, y);
			int w2 = edge(x0, y0, x1, y1, x, y);
			if ((w0 >= 0 && w1 >= 0 && w2 >= 0) ||
			    (w0 <= 0 && w1 <= 0 && w2 <= 0))
				eink_pixel(e, x, y, INK);
		}
}
static void thick_line(eink_t *e, int x0, int y0, int x1, int y1, int rad)
{
	int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;
	for (;;) {
		fdisc(e, x0, y0, rad, INK);
		if (x0 == x1 && y0 == y1) break;
		int e2 = 2 * err;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

// A centered square "icon box" inside a button rect.
static rect_t icon_box(rect_t r, double frac)
{
	int s = (int) ((r.w < r.h ? r.w : r.h) * frac);
	return (rect_t){ r.x + (r.w - s) / 2, r.y + (r.h - s) / 2, s, s };
}

// -------------------------------------------------------------- top icons ---
static void icon_folder(eink_t *e, rect_t b)
{
	eink_fill(e, b.x, b.y + b.h / 6, b.w * 2 / 5, b.h / 5, INK);         // tab
	eink_fill(e, b.x, b.y + b.h / 3, b.w, b.h * 3 / 5, INK);            // body
	eink_fill(e, b.x + 6, b.y + b.h / 3 + 8, b.w - 12, b.h * 3 / 5 - 14, PAPER);
	frame(e, (rect_t){ b.x, b.y + b.h / 3, b.w, b.h * 3 / 5 }, 5, INK);
}
// prev/next are "skip" glyphs (triangle + bar) so they don't look like play
static void icon_prev(eink_t *e, rect_t b)
{
	int bw = b.w / 6;
	eink_fill(e, b.x, b.y, bw, b.h, INK);
	fill_tri(e, b.x + b.w, b.y, b.x + b.w, b.y + b.h, b.x + bw + 4, b.y + b.h / 2);
}
static void icon_next(eink_t *e, rect_t b)
{
	int bw = b.w / 6;
	fill_tri(e, b.x, b.y, b.x, b.y + b.h, b.x + b.w - bw - 4, b.y + b.h / 2);
	eink_fill(e, b.x + b.w - bw, b.y, bw, b.h, INK);
}
static void icon_play(eink_t *e, rect_t b)
{
	fill_tri(e, b.x, b.y, b.x, b.y + b.h, b.x + b.w, b.y + b.h / 2);
}
static void icon_pause(eink_t *e, rect_t b)
{
	int bw = b.w / 3;
	eink_fill(e, b.x, b.y, bw, b.h, INK);
	eink_fill(e, b.x + b.w - bw, b.y, bw, b.h, INK);
}
static void icon_shuffle(eink_t *e, rect_t b)
{
	thick_line(e, b.x, b.y, b.x + b.w, b.y + b.h, 3);
	thick_line(e, b.x, b.y + b.h, b.x + b.w, b.y, 3);
	fill_tri(e, b.x + b.w, b.y, b.x + b.w - b.w / 4, b.y, b.x + b.w, b.y + b.h / 4);
	fill_tri(e, b.x + b.w, b.y + b.h, b.x + b.w - b.w / 4, b.y + b.h, b.x + b.w, b.y + b.h - b.h / 4);
}
static void icon_lock(eink_t *e, rect_t b)
{
	int cx = b.x + b.w / 2;
	int bodyY = b.y + b.h * 9 / 20;
	ring(e, cx, bodyY, b.w * 7 / 20, b.w * 4 / 20, true);      // shackle
	eink_fill(e, b.x + b.w / 6, bodyY, b.w * 2 / 3, b.h - (bodyY - b.y), INK);
	fdisc(e, cx, bodyY + b.h / 5, 6, PAPER);                    // keyhole
}
static void icon_exit(eink_t *e, rect_t b)
{
	frame(e, (rect_t){ b.x, b.y, b.w / 2, b.h }, 5, INK);       // door
	int my = b.y + b.h / 2;
	thick_line(e, b.x + b.w / 3, my, b.x + b.w, my, 3);         // arrow shaft
	fill_tri(e, b.x + b.w, my, b.x + b.w - b.w / 4, my - b.h / 5,
		 b.x + b.w - b.w / 4, my + b.h / 5);
}

static void draw_top_icon(eink_t *e, int i, const config_t *cfg, bool playing)
{
	rect_t r = top_icon(e, i);
	bool active = (i == 4 && cfg->shuffle);   // shuffle-on highlights
	eink_fill(e, r.x, r.y, r.w, r.h, active ? GRAY_SEL : PAPER);
	frame(e, r, 3, INK);
	rect_t b = icon_box(r, 0.5);
	switch (i) {
	case 0: icon_folder(e, b); break;
	case 1: icon_prev(e, b); break;
	case 2: icon_next(e, b); break;
	case 3: playing ? icon_pause(e, b) : icon_play(e, b); break;
	case 4: icon_shuffle(e, b); break;
	case 5: icon_lock(e, b); break;
	case 6: icon_exit(e, b); break;
	}
}

// --------------------------------------------------------- bottom controls ---
static void draw_cell(eink_t *e, rect_t r, const char *l1, const char *l2, bool active)
{
	eink_fill(e, r.x, r.y, r.w, r.h, active ? GRAY_SEL : PAPER);
	frame(e, r, active ? 7 : 3, INK);
	int fh = e->font_h;
	if (l2 && l2[0]) {
		text_center(e, r, r.h / 2 - fh - 2, l1);
		text_center(e, r, r.h / 2 + 2, l2);
	} else {
		text_center(e, r, (r.h - fh) / 2, l1);
	}
	if (active)  // comic dog-ear in the top-right corner
		fill_tri(e, r.x + r.w - 26, r.y, r.x + r.w, r.y, r.x + r.w, r.y + 26);
}
static void draw_slider(eink_t *e, int row, const char *label, int val, int lo, int hi)
{
	rect_t r = prow(e, row);
	eink_fill(e, r.x, r.y, r.w, r.h, PAPER);
	frame(e, r, 2, INK);
	int ty = r.y + (r.h - e->font_h) / 2;
	eink_text(e, 16, ty, label);
	int x0, x1, cy;
	slider_track(e, row, &x0, &x1, &cy);
	eink_fill(e, x0, cy - 3, x1 - x0, 6, INK);                 // rail
	int kx = x0 + (val - lo) * (x1 - x0) / (hi - lo);
	fdisc(e, kx, cy, 20, PAPER);                              // round knob
	ring(e, kx, cy, 20, 16, false);                           // knob outline
	char v[16];
	snprintf(v, sizeof(v), "%d", val);
	eink_text(e, x1 + 24, ty, v);
}

// Style cell drawn menu-style: the selected one is a solid dark block.
static void draw_style_cell(eink_t *e, rect_t r, const char *label, bool sel)
{
	int fh = e->font_h;
	if (sel) {
		eink_fill(e, r.x, r.y, r.w, r.h, INK);
		int tw = (int) strlen(label) * e->font_w;
		eink_text_inv(e, r.x + (r.w - tw) / 2, r.y + (r.h - fh) / 2, label);
	} else {
		eink_fill(e, r.x, r.y, r.w, r.h, PAPER);
		frame(e, r, 3, INK);
		text_center(e, r, (r.h - fh) / 2, label);
	}
}

// Small portrait/landscape indicator: a tall or wide framed rectangle.
static void draw_orient(eink_t *e, int x, int cy, bool portrait)
{
	rect_t r = portrait ? (rect_t){ x, cy - 16, 24, 32 }
			    : (rect_t){ x, cy - 12, 32, 24 };
	eink_fill(e, r.x, r.y, r.w, r.h, PAPER);
	frame(e, r, 3, INK);
}

void ui_draw_bars(eink_t *e, const config_t *cfg, const char *name,
		  int idx, int count, bool playing, bool portrait, int batt)
{
	int W = (int) e->w, fw = e->font_w, fh = e->font_h, ty = (CAPTION_H - fh) / 2;

	// caption: name (left); battery, orientation, counter (right)
	eink_fill(e, 0, 0, W, CAPTION_H, PAPER);
	eink_fill(e, 0, CAPTION_H - 3, W, 3, INK);
	char nm[64];
	int maxc = (W - 460) / fw;
	if (maxc < 4) maxc = 4;
	snprintf(nm, sizeof(nm), "%.*s", maxc, name && name[0] ? name : "(no images)");
	eink_text(e, 16, ty, nm);

	char ctr[32];
	snprintf(ctr, sizeof(ctr), "%d/%d", count ? idx + 1 : 0, count);
	int ctrx = W - (int) strlen(ctr) * fw - 16;
	eink_text(e, ctrx, ty, ctr);
	int rx = ctrx;
	if (count) {
		rx -= 44;
		draw_orient(e, rx, CAPTION_H / 2, portrait);
	}
	if (batt >= 0) {
		char bs[16];
		snprintf(bs, sizeof(bs), "%d%%", batt);
		int bx = rx - 20 - (int) strlen(bs) * fw;
		eink_text(e, bx, ty, bs);
	}

	// top icon row
	for (int i = 0; i < TOP_ICONS; ++i)
		draw_top_icon(e, i, cfg, playing);

	// style row (menu-style: selected = dark block)
	for (int i = 0; i < N_REND; ++i)
		draw_style_cell(e, style_cell(e, i), REND_NAMES[i], cfg->render == i);

	// sliders
	draw_slider(e, 1, "Bright", cfg->brightness, -100, 100);
	draw_slider(e, 2, "Contrast", cfg->contrast, -100, 100);
	draw_slider(e, 3, "Shades", cfg->shades, SHADES_MIN, SHADES_MAX);

	// toggle row: Fit / Rotate / Speed / Effect / Light / Stamp / Reset
	char rot[16], spd[16];
	snprintf(rot, sizeof(rot), "%d", cfg->rotate);
	if (DURATIONS[cfg->duration_idx] == 0) snprintf(spd, sizeof(spd), "Inf");
	else snprintf(spd, sizeof(spd), "%ds", DURATIONS[cfg->duration_idx]);
	const char *lname = LIGHT_NAMES[cfg->light];
	draw_cell(e, toggle_cell(e, 0), "Fit", FIT_NAMES[cfg->fit], false);
	draw_cell(e, toggle_cell(e, 1), "Rotate", rot, false);
	draw_cell(e, toggle_cell(e, 2), "Speed", spd, false);
	draw_cell(e, toggle_cell(e, 3), "Effect", TRANS_NAMES[cfg->transition], false);
	draw_cell(e, toggle_cell(e, 4), "Light", lname, false);
	draw_cell(e, toggle_cell(e, 5), "Stamp", cfg->stamp ? "On" : "Off", cfg->stamp);
	draw_cell(e, toggle_cell(e, 6), "Reset", "", false);
}

// ------------------------------------------------ retro frame (lock view) ---
void ui_draw_frame(eink_t *e)
{
	int W = (int) e->w, H = (int) e->h, m = 16;
	rect_t o = { m, m, W - 2 * m, H - 2 * m };
	eink_fill(e, o.x, o.y, o.w, 12, INK);
	eink_fill(e, o.x, o.y + o.h - 12, o.w, 12, INK);
	eink_fill(e, o.x, o.y, 12, o.h, INK);
	eink_fill(e, o.x + o.w - 12, o.y, 12, o.h, INK);
	rect_t in = { m + 22, m + 22, W - 2 * (m + 22), H - 2 * (m + 22) };
	frame(e, in, 4, INK);
	int cs = 34, cxp[2] = { o.x - 4, o.x + o.w - cs + 4 };
	int cyp[2] = { o.y - 4, o.y + o.h - cs + 4 };
	for (int a = 0; a < 2; ++a)
		for (int b = 0; b < 2; ++b) {
			eink_fill(e, cxp[a], cyp[b], cs, cs, INK);
			eink_fill(e, cxp[a] + 8, cyp[b] + 8, cs - 16, cs - 16, PAPER);
		}
}

// ---------------------------------------------------------------- hit-test ---
static int slider_value(const eink_t *e, int row, int x, int lo, int hi)
{
	int x0, x1, cy;
	slider_track(e, row, &x0, &x1, &cy);
	if (x < x0) x = x0;
	if (x > x1) x = x1;
	return lo + (x - x0) * (hi - lo) / (x1 - x0);
}

ui_action_t ui_hit(const eink_t *e, const config_t *cfg, int x, int y, int *val)
{
	(void) cfg;
	if (y >= CAPTION_H && y < TOPBAR_H) {
		static const ui_action_t map[TOP_ICONS] = {
			UA_FOLDER, UA_PREV, UA_NEXT, UA_PLAYPAUSE, UA_SHUFFLE, UA_LOCK, UA_EXIT
		};
		int cw = (int) e->w / TOP_ICONS, c = x / cw;
		if (c >= 0 && c < TOP_ICONS)
			return map[c];
		return UA_NONE;
	}
	if (y < panel_y0(e))
		return UA_NONE;  // caption or bare image band
	int row = (y - panel_y0(e)) / PROW_H;
	switch (row) {
	case 0: { int c = x / ((int) e->w / N_STYLE_CELLS);
		  if (c >= N_REND) c = N_REND - 1;
		  *val = c; return UA_STYLE; }
	case 1: *val = slider_value(e, 1, x, -100, 100); return UA_BRIGHTNESS;
	case 2: *val = slider_value(e, 2, x, -100, 100); return UA_CONTRAST;
	case 3: *val = slider_value(e, 3, x, SHADES_MIN, SHADES_MAX); return UA_SHADES;
	default: {
		int c = x / ((int) e->w / N_TOGGLE_CELLS);
		switch (c) {
		case 0: return UA_FIT;
		case 1: return UA_ROTATE;
		case 2: return UA_DURATION;
		case 3: return UA_TRANSITION;
		case 4: return UA_LIGHT;
		case 5: return UA_STAMP;
		default: return UA_RESET;
		}
	}
	}
}

ui_action_t ui_image_tap(const eink_t *e, int x, int y)
{
	(void) y;
	int W = (int) e->w;
	if (x < W / 3) return UA_PREV;
	if (x > 2 * W / 3) return UA_NEXT;
	return UA_NONE;  // center -> caller shows bars
}

void ui_toast(eink_t *e, const char *l1, const char *l2)
{
	int W = (int) e->w, H = (int) e->h, fh = e->font_h;
	int bw = 640, bh = 230, bx = (W - bw) / 2, by = (H - bh) / 2;
	eink_fill(e, bx, by, bw, bh, PAPER);
	frame(e, (rect_t){ bx, by, bw, bh }, 5, INK);
	text_center(e, (rect_t){ bx, by, bw, bh }, bh / 2 - fh - 4, l1);
	if (l2 && l2[0])
		text_center(e, (rect_t){ bx, by, bw, bh }, bh / 2 + 4, l2);
	eink_flush_flash(e);
}
