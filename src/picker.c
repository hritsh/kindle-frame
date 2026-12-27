#include "picker.h"

#include <dirent.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "slideshow.h"

#define MAX_FOLDERS 512
#define MAX_IMG     2048
#define HEADER_H    110
#define CTRL_H      110
#define ROW_H       74

typedef struct {
	char cur[PATH_MAX_LEN];
	char sub[MAX_FOLDERS][256];   // sub-folders
	char img[MAX_IMG][256];       // image files in cur
	int  nsub, nimg;
	int  top;                     // scroll: first visible combined row
} pstate_t;

static pstate_t P;  // large; keep off the stack

static int cmp(const void *a, const void *b) { return strcasecmp(a, b); }

static void join(char *out, int sz, const char *dir, const char *name)
{
	if (!strcmp(dir, "/")) snprintf(out, sz, "/%s", name);
	else                   snprintf(out, sz, "%s/%s", dir, name);
}

static void scan(pstate_t *p)
{
	p->nsub = p->nimg = p->top = 0;
	DIR *d = opendir(p->cur);
	if (!d)
		return;
	struct dirent *e;
	while ((e = readdir(d))) {
		if (e->d_name[0] == '.')
			continue;
		char full[PATH_MAX_LEN];
		join(full, sizeof(full), p->cur, e->d_name);
		struct stat st;
		if (stat(full, &st) != 0)
			continue;
		if (S_ISDIR(st.st_mode)) {
			if (p->nsub < MAX_FOLDERS)
				snprintf(p->sub[p->nsub++], 256, "%s", e->d_name);
		} else if (slideshow_is_image(e->d_name)) {
			if (p->nimg < MAX_IMG)
				snprintf(p->img[p->nimg++], 256, "%s", e->d_name);
		}
	}
	closedir(d);
	qsort(p->sub, (size_t) p->nsub, 256, cmp);
	qsort(p->img, (size_t) p->nimg, 256, cmp);
}

static int total(const pstate_t *p) { return p->nsub + p->nimg; }
static int rows_visible(const eink_t *e)
{
	return ((int) e->h - HEADER_H - CTRL_H) / ROW_H;
}
static rect_t ctrl_rect(const eink_t *e, int i)
{
	int cw = (int) e->w / 5;
	return (rect_t){ i * cw, (int) e->h - CTRL_H, cw, CTRL_H };
}

static void frame(eink_t *e, rect_t r, int t)
{
	eink_fill(e, r.x, r.y, r.w, t, INK);
	eink_fill(e, r.x, r.y + r.h - t, r.w, t, INK);
	eink_fill(e, r.x, r.y, t, r.h, INK);
	eink_fill(e, r.x + r.w - t, r.y, t, r.h, INK);
}
static void btn(eink_t *e, rect_t r, const char *s)
{
	eink_fill(e, r.x, r.y, r.w, r.h, PAPER);
	frame(e, r, 3);
	int tw = (int) strlen(s) * e->font_w;
	eink_text(e, r.x + (r.w - tw) / 2, r.y + (r.h - e->font_h) / 2, s);
}

// little glyphs so folders vs images read at a glance
static void glyph_folder(eink_t *e, int x, int y)
{
	eink_fill(e, x, y - 8, 22, 8, INK);
	eink_fill(e, x, y, 40, 26, INK);
	eink_fill(e, x + 4, y + 4, 32, 18, PAPER);
}
static void glyph_image(eink_t *e, int x, int y)
{
	frame(e, (rect_t){ x, y - 8, 40, 34 }, 3);
	eink_fill(e, x + 6, y + 2, 10, 10, INK);          // "sun"
	eink_fill(e, x + 4, y + 18, 32, 6, INK);          // "horizon"
}

static void draw(eink_t *e, const pstate_t *p)
{
	int W = (int) e->w, H = (int) e->h, fw = e->font_w, fh = e->font_h;
	eink_fill(e, 0, 0, W, H, PAPER);

	char path[80];
	snprintf(path, sizeof(path), "%.*s", (W - 28) / fw, p->cur);
	eink_text(e, 14, 18, path);
	char info[64];
	snprintf(info, sizeof(info), "%d folders   %d images", p->nsub, p->nimg);
	eink_text(e, 14, 18 + fh + 10, info);
	eink_fill(e, 0, HEADER_H - 3, W, 3, INK);

	int rv = rows_visible(e), tot = total(p);
	for (int i = 0; i < rv && p->top + i < tot; ++i) {
		int idx = p->top + i;
		int ry = HEADER_H + i * ROW_H;
		frame(e, (rect_t){ 8, ry + 4, W - 16, ROW_H - 8 }, 2);
		int gy = ry + ROW_H / 2 - 10;
		if (idx < p->nsub) {
			glyph_folder(e, 22, gy);
			eink_text(e, 78, ry + (ROW_H - fh) / 2, p->sub[idx]);
		} else {
			glyph_image(e, 22, gy);
			eink_text(e, 78, ry + (ROW_H - fh) / 2, p->img[idx - p->nsub]);
		}
	}
	if (tot == 0)
		eink_text(e, 22, HEADER_H + 24, "(empty folder)");

	static const char *labels[5] = { "Up", "Use This", "Cancel", "Pg Up", "Pg Dn" };
	for (int i = 0; i < 5; ++i)
		btn(e, ctrl_rect(e, i), labels[i]);

	eink_flush_flash(e);
}

static int hit_row(const eink_t *e, const pstate_t *p, int y)
{
	if (y < HEADER_H || y >= (int) e->h - CTRL_H)
		return -1;
	int i = (y - HEADER_H) / ROW_H, idx = p->top + i;
	return (idx < total(p)) ? idx : -1;
}

int picker_run(eink_t *e, touch_t *tc, buttons_t *btn_dev, const char *start_dir,
	       char *out, int out_sz, char *out_img, int out_img_sz)
{
	out_img[0] = '\0';
	snprintf(P.cur, sizeof(P.cur), "%s", start_dir);
	DIR *chk = opendir(P.cur);
	if (chk) closedir(chk);
	else snprintf(P.cur, sizeof(P.cur), "/mnt/us");
	scan(&P);
	draw(e, &P);

	struct pollfd pfds[1 + BUTTONS_MAX];
	int nfds = 1 + btn_dev->n;
	pfds[0].fd = touch_fd(tc);
	pfds[0].events = POLLIN;
	for (int i = 0; i < btn_dev->n; ++i) {
		pfds[1 + i].fd = btn_dev->fd[i];
		pfds[1 + i].events = POLLIN;
	}

	int rv = rows_visible(e);
	for (;;) {
		for (int i = 0; i < nfds; ++i)
			pfds[i].revents = 0;
		if (poll(pfds, nfds, -1) < 0)
			continue;

		for (int i = 0; i < btn_dev->n; ++i) {
			if (!(pfds[1 + i].revents & POLLIN))
				continue;
			switch (buttons_read(btn_dev->fd[i])) {
			case BTN_QUIT: return -1;
			case BTN_PREV: if (P.top > 0) { P.top -= rv; if (P.top < 0) P.top = 0; draw(e, &P); } break;
			case BTN_NEXT: if (P.top + rv < total(&P)) { P.top += rv; draw(e, &P); } break;
			default: break;
			}
		}

		if (!(pfds[0].revents & POLLIN))
			continue;
		touch_event_t ev;
		if (!touch_next(tc, &ev))
			return 0;
		if (ev.type != TOUCH_DOWN)
			continue;

		if (pt_in(ctrl_rect(e, 0), ev.x, ev.y)) {          // Up
			char *slash = strrchr(P.cur, '/');
			if (slash && slash != P.cur) *slash = '\0';
			else snprintf(P.cur, sizeof(P.cur), "/");
			scan(&P);
			draw(e, &P);
			continue;
		}
		if (pt_in(ctrl_rect(e, 1), ev.x, ev.y)) {          // Use This folder
			snprintf(out, out_sz, "%s", P.cur);
			return 1;
		}
		if (pt_in(ctrl_rect(e, 2), ev.x, ev.y))            // Cancel
			return 0;
		if (pt_in(ctrl_rect(e, 3), ev.x, ev.y)) {          // Pg Up
			if (P.top > 0) { P.top -= rv; if (P.top < 0) P.top = 0; draw(e, &P); }
			continue;
		}
		if (pt_in(ctrl_rect(e, 4), ev.x, ev.y)) {          // Pg Dn
			if (P.top + rv < total(&P)) { P.top += rv; draw(e, &P); }
			continue;
		}

		int row = hit_row(e, &P, ev.y);
		if (row < 0)
			continue;
		if (row < P.nsub) {                                 // folder -> navigate
			char next[PATH_MAX_LEN];
			join(next, sizeof(next), P.cur, P.sub[row]);
			snprintf(P.cur, sizeof(P.cur), "%s", next);
			scan(&P);
			draw(e, &P);
		} else {                                            // image -> use & start here
			snprintf(out, out_sz, "%s", P.cur);
			snprintf(out_img, out_img_sz, "%s", P.img[row - P.nsub]);
			return 1;
		}
	}
}
