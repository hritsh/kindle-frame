// Kindle Frame - an e-ink photo slideshow for jailbroken Kindles.
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "buttons.h"
#include "config.h"
#include "eink.h"
#include "img.h"
#include "picker.h"
#include "slideshow.h"
#include "touch.h"
#include "ui.h"

#define BAR_AUTOHIDE 8  // seconds of no interaction before overlays hide

static volatile sig_atomic_t g_run = 1;
static void on_signal(int sig) { (void) sig; g_run = 0; }

typedef struct {
	eink_t      e;
	touch_t     tc;
	buttons_t   btn;
	config_t    cfg;
	slideshow_t show;
	uint8_t    *frame;   // W*H processed grayscale of the current image
	int         W, H;
	bool        bars;    // overlays visible
	bool        playing; // slideshow auto-advancing
	img_info_t  info;    // current image orientation / capture time
	int         batt;    // last-read battery %, -1 = unknown
} app_t;

static time_t now(void) { return time(NULL); }

// Battery percentage via powerd (-1 if unavailable). Forks a shell, so only
// call on user actions (menu open), never on a hot path.
static int read_batt(void)
{
	FILE *p = popen("lipc-get-prop com.lab126.powerd battLevel 2>/dev/null", "r");
	if (!p)
		return -1;
	int v = -1;
	if (fscanf(p, "%d", &v) != 1)
		v = -1;
	pclose(p);
	return v;
}

// Set the frontlight to a LIGHTS[] level (idx < 0 leaves it untouched).
static void set_frontlight(int idx)
{
	if (idx < 0 || idx >= N_LIGHT)
		return;
	char cmd[96];
	snprintf(cmd, sizeof(cmd),
		 "lipc-set-prop com.lab126.powerd flIntensity %d", LIGHTS[idx]);
	if (system(cmd) != 0)
		fprintf(stderr, "[kindle-frame] frontlight set failed\n");
}

// Ask powerd to suspend the device (photo stays on the e-ink panel). Returns
// once the device has resumed. Best-effort across firmware variants.
static void request_suspend(void)
{
	if (system("powerd_test -s >/dev/null 2>&1 || "
		   "lipc-set-prop com.lab126.powerd powerButton 1 >/dev/null 2>&1") != 0)
		fprintf(stderr, "[kindle-frame] suspend request failed\n");
}

// Render the current slide into g->frame (white if none/undecodable).
static void render_current(app_t *g)
{
	char path[PATH_MAX_LEN];
	if (!slideshow_current_path(&g->show, path, sizeof(path)) ||
	    !img_render(path, &g->cfg, g->frame, g->W, g->H, &g->info))
		memset(g->frame, PAPER, (size_t) g->W * g->H);
}

// Blit the whole processed frame to the panel (no refresh).
static void blit_frame(app_t *g)
{
	eink_blit(&g->e, g->frame, g->W, 0, 0, g->W, g->H);
}

// Push g->frame to the panel. Everything ends on a clean flashing refresh --
// plain (non-flashing) GC16 ghosts badly when swapping whole photos.
static void present(app_t *g, int transition)
{
	eink_t *e = &g->e;
	if (transition == TRANS_WIPE) {
		int bands = 8, bw = (g->W + bands - 1) / bands;
		for (int i = 0; i < bands; ++i) {
			int x = i * bw, w = (x + bw > g->W) ? g->W - x : bw;
			eink_blit(e, g->frame, g->W, x, 0, w, g->H);
			eink_flush(e, x, 0, w, g->H, true);   // fast A2 reveal band
		}
		blit_frame(g);        // then one clean flashing GC16 over everything
		eink_flush_flash(e);
	} else {
		blit_frame(g);
		eink_flush_flash(e);
	}
}

// Draw overlays over the current framebuffer (no refresh).
static void paint_bars(app_t *g)
{
	ui_draw_bars(&g->e, &g->cfg, slideshow_current_name(&g->show),
		     g->show.pos, g->show.count, g->playing, g->info.portrait, g->batt);
}

// Show/redraw the bars when the underlying image is unchanged: only the two
// bar rects need refreshing (the middle image is already correct on screen).
static void commit_bars_only(app_t *g)
{
	paint_bars(g);
	rect_t t = ui_top_rect(&g->e), b = ui_bot_rect(&g->e);
	eink_flush(&g->e, t.x, t.y, t.w, t.h, false);
	eink_flush(&g->e, b.x, b.y, b.w, b.h, false);
}

// Commit a *new* image with the bars up: blit the whole frame (so the middle
// preview updates too), draw the bars on top, and do one full clean refresh.
static void commit_image_with_bars(app_t *g)
{
	blit_frame(g);
	paint_bars(g);
	eink_flush_flash(&g->e);
}

// Re-blit the image under the overlay rects and refresh them (hide the bars).
static void hide_bars(app_t *g)
{
	g->bars = false;
	rect_t t = ui_top_rect(&g->e), b = ui_bot_rect(&g->e);
	eink_blit(&g->e, g->frame, g->W, t.x, t.y, t.w, t.h);
	eink_blit(&g->e, g->frame, g->W, b.x, b.y, b.w, b.h);
	eink_flush(&g->e, t.x, t.y, t.w, t.h, false);
	eink_flush(&g->e, b.x, b.y, b.w, b.h, false);
}

// Re-render the current slide after a setting change. `big` picks a full
// flashing refresh (structural changes: style/fit/rotate) vs a lighter
// non-flashing GC16 (small slider tweaks) that avoids the black flash.
static void refresh_image(app_t *g, bool big)
{
	render_current(g);
	blit_frame(g);
	if (g->bars)
		paint_bars(g);
	if (big)
		eink_flush_flash(&g->e);
	else
		eink_flush(&g->e, 0, 0, g->W, g->H, false);
}

static void advance(app_t *g, bool fwd)
{
	if (g->show.count <= 0)
		return;
	fwd ? slideshow_next(&g->show) : slideshow_prev(&g->show);
	render_current(g);
	if (g->bars)
		commit_image_with_bars(g);
	else
		present(g, g->cfg.transition);
}

// --- lock mode: a retro frame around the current photo, app idle -----------
// Blocks (0% CPU) showing the framed photo until a tap or the power button.
static void enter_lock(app_t *g)
{
	eink_blit(&g->e, g->frame, g->W, 0, 0, g->W, g->H);
	ui_draw_frame(&g->e);  // lock always shows the retro frame
	eink_flush_flash(&g->e);
	request_suspend();  // sleep the device; the framed photo stays on the panel

	struct pollfd pfds[1 + BUTTONS_MAX];
	int nfds = 1 + g->btn.n;
	pfds[0].fd = touch_fd(&g->tc);
	pfds[0].events = POLLIN;
	for (int i = 0; i < g->btn.n; ++i) {
		pfds[1 + i].fd = g->btn.fd[i];
		pfds[1 + i].events = POLLIN;
	}
	bool locked = true;
	while (locked && g_run) {
		for (int i = 0; i < nfds; ++i)
			pfds[i].revents = 0;
		if (poll(pfds, nfds, -1) < 0) {
			if (errno == EINTR) continue;
			break;
		}
		for (int i = 0; i < g->btn.n; ++i)
			if (pfds[1 + i].revents & POLLIN)
				if (buttons_read(g->btn.fd[i]) != BTN_NONE)
					locked = false;  // any button (incl. power) unlocks
		if (pfds[0].revents & POLLIN) {
			touch_event_t ev;
			if (touch_next(&g->tc, &ev) && ev.type == TOUCH_DOWN)
				locked = false;
		}
	}
	present(g, TRANS_FLASH);  // redraw the clean photo (border gone)
	g->bars = false;
}

// Load a folder as the new slideshow and remember it for next launch.
static void load_folder(app_t *g, const char *dir)
{
	slideshow_load(&g->show, dir, g->cfg.shuffle);
	snprintf(g->cfg.last_dir, sizeof(g->cfg.last_dir), "%s", dir);
	config_save(&g->cfg);
	render_current(g);
}

// Returns false if the app should quit.
static bool do_pick(app_t *g)
{
	char chosen[PATH_MAX_LEN], img[256];
	const char *start = g->show.dir[0] ? g->show.dir : DEFAULT_DIR;
	int r = picker_run(&g->e, &g->tc, &g->btn, start,
			   chosen, sizeof(chosen), img, sizeof(img));
	if (r < 0)
		return false;
	if (r == 1) {
		load_folder(g, chosen);
		if (img[0])
			slideshow_seek(&g->show, img);
		render_current(g);
	}
	g->bars = false;
	present(g, TRANS_FLASH);
	return true;
}

// Handle a tap on an overlay control. Returns false if the app should quit.
static bool handle_action(app_t *g, ui_action_t a, int val)
{
	config_t *c = &g->cfg;
	bool img_changed = false, bars_changed = true, big = true;

	switch (a) {
	case UA_FOLDER:
		if (!do_pick(g))
			return false;
		return true;
	case UA_PREV: advance(g, false); return true;
	case UA_NEXT: advance(g, true);  return true;
	case UA_PLAYPAUSE: g->playing = !g->playing; break;
	case UA_SHUFFLE:
		c->shuffle = !c->shuffle;
		slideshow_reshuffle(&g->show, c->shuffle);
		break;
	case UA_DURATION:  c->duration_idx = (c->duration_idx + 1) % N_DURATIONS; break;
	case UA_TRANSITION: c->transition = (c->transition + 1) % N_TRANS_SEL; break;
	case UA_LOCK: enter_lock(g); return true;
	case UA_EXIT: return false;
	// slider tweaks: light (non-flashing) refresh so they feel responsive
	case UA_BRIGHTNESS: c->brightness = val; img_changed = true; big = false; break;
	case UA_CONTRAST:   c->contrast = val;   img_changed = true; big = false; break;
	case UA_SHADES:     c->shades = val;     img_changed = true; big = false; break;
	// structural changes: full flashing refresh
	case UA_FIT:    c->fit = (c->fit + 1) % N_FIT;      img_changed = true; break;
	case UA_ROTATE: c->rotate = (c->rotate + 90) % 360; img_changed = true; break;
	case UA_STYLE:  c->render = val;                    img_changed = true; break;
	case UA_STAMP:  c->stamp = !c->stamp;               img_changed = true; break;
	case UA_LIGHT:
		c->light = (c->light + 1) % N_LIGHT;
		set_frontlight(c->light);
		break;
	case UA_RESET: {
		char keep[PATH_MAX_LEN];
		snprintf(keep, sizeof(keep), "%s", c->last_dir);
		config_defaults(c);
		snprintf(c->last_dir, sizeof(c->last_dir), "%s", keep);
		img_changed = true;
		break;
	}
	default: bars_changed = false; break;
	}

	if (img_changed)
		refresh_image(g, big);
	else if (bars_changed)
		commit_bars_only(g);
	config_save(c);
	return true;
}

int main(void)
{
	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);

	app_t g;
	memset(&g, 0, sizeof(g));
	if (!eink_init(&g.e)) { fprintf(stderr, "[kindle-frame] eink init failed\n"); return 1; }
	g.W = (int) g.e.w;
	g.H = (int) g.e.h;
	g.frame = malloc((size_t) g.W * g.H);
	if (!g.frame) { eink_close(&g.e); return 1; }
	g.batt = -1;
	if (!touch_open(&g.tc, g.e.w, g.e.h)) {
		fprintf(stderr, "[kindle-frame] no touchscreen\n");
		free(g.frame); eink_close(&g.e); return 1;
	}
	buttons_open(&g.btn);
	config_load(&g.cfg);
	set_frontlight(g.cfg.light);  // apply the saved frontlight level (if any)

	// Auto-load the last-used folder if any, else the standard photos dir.
	const char *start = g.cfg.last_dir[0] ? g.cfg.last_dir : DEFAULT_DIR;
	slideshow_load(&g.show, start, g.cfg.shuffle);
	g.playing = true;
	g.bars = false;

	if (g.show.count == 0) {
		ui_toast(&g.e, "No images found", "pick a folder");
		if (!do_pick(&g)) g_run = 0;
	} else {
		render_current(&g);
		present(&g, TRANS_FLASH);
	}

	time_t last_shown = now(), bars_at = 0;

	struct pollfd pfds[1 + BUTTONS_MAX];
	int nfds = 1 + g.btn.n;
	pfds[0].fd = touch_fd(&g.tc);
	pfds[0].events = POLLIN;
	for (int i = 0; i < g.btn.n; ++i) {
		pfds[1 + i].fd = g.btn.fd[i];
		pfds[1 + i].events = POLLIN;
	}

	while (g_run) {
		int dur = DURATIONS[g.cfg.duration_idx];
		int timeout = -1;
		if (g.playing && !g.bars && dur > 0) {
			int left = dur - (int) (now() - last_shown);
			timeout = (left < 0 ? 0 : left) * 1000;
		} else if (g.bars) {
			int left = BAR_AUTOHIDE - (int) (now() - bars_at);
			timeout = (left < 0 ? 0 : left) * 1000;
		}

		for (int i = 0; i < nfds; ++i)
			pfds[i].revents = 0;
		int pr = poll(pfds, nfds, timeout);
		if (pr < 0) { if (errno == EINTR) continue; break; }

		if (pr == 0) {  // timeout
			if (g.playing && !g.bars && dur > 0) {
				advance(&g, true);
				last_shown = now();
			} else if (g.bars && now() - bars_at >= BAR_AUTOHIDE) {
				hide_bars(&g);
			}
			continue;
		}

		// physical buttons: power = lock (not quit), bezel = prev/next
		for (int i = 0; i < g.btn.n && g_run; ++i) {
			if (!(pfds[1 + i].revents & POLLIN))
				continue;
			switch (buttons_read(g.btn.fd[i])) {
			case BTN_QUIT: enter_lock(&g); last_shown = now(); break;
			case BTN_PREV: advance(&g, false); last_shown = now(); break;
			case BTN_NEXT: advance(&g, true);  last_shown = now(); break;
			default: break;
			}
		}
		if (!g_run) break;

		if (!(pfds[0].revents & POLLIN))
			continue;
		touch_event_t ev;
		if (!touch_next(&g.tc, &ev))
			break;
		if (ev.type != TOUCH_DOWN)
			continue;

		if (g.bars) {
			int val = 0;
			ui_action_t a = ui_hit(&g.e, &g.cfg, ev.x, ev.y, &val);
			if (a == UA_NONE) {
				hide_bars(&g);
			} else {
				if (!handle_action(&g, a, val)) { g_run = 0; break; }
				bars_at = now();
				last_shown = now();
			}
		} else {
			ui_action_t t = ui_image_tap(&g.e, ev.x, ev.y);
			if (t == UA_PREV) { advance(&g, false); last_shown = now(); }
			else if (t == UA_NEXT) { advance(&g, true); last_shown = now(); }
			else {  // center tap -> show overlays
				g.bars = true;
				g.batt = read_batt();
				commit_bars_only(&g);
				bars_at = now();
			}
		}
	}

	config_save(&g.cfg);
	eink_fill(&g.e, 0, 0, g.W, g.H, PAPER);
	eink_flush_flash(&g.e);
	buttons_close(&g.btn);
	touch_close(&g.tc);
	free(g.frame);
	eink_close(&g.e);
	return 0;
}
