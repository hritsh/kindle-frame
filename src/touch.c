#include "touch.h"

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

// Calibration knobs. The touch panel is physically portrait, but we run the
// display rotated to landscape, so we swap axes and flip one. These defaults
// assume a clockwise (FB_ROTATE_CW) panel rotation; if strokes land mirrored
// or inverted, flip TOUCH_FLIP_X / TOUCH_FLIP_Y (rebuild with e.g.
// CPPFLAGS += -DTOUCH_FLIP_X=0).
#ifndef TOUCH_SWAP_XY
#define TOUCH_SWAP_XY 0
#endif
#ifndef TOUCH_FLIP_X
#define TOUCH_FLIP_X 0
#endif
#ifndef TOUCH_FLIP_Y
#define TOUCH_FLIP_Y 0
#endif

#define BITS_PER_LONG (8 * (int) sizeof(long))

static int test_bit(const unsigned long *arr, int bit)
{
	return (arr[bit / BITS_PER_LONG] >> (bit % BITS_PER_LONG)) & 1UL;
}

bool touch_open(touch_t *t, uint32_t screen_w, uint32_t screen_h)
{
	memset(t, 0, sizeof(*t));
	t->fd = -1;
	t->screen_w = screen_w;
	t->screen_h = screen_h;

	char path[64];
	for (int i = 0; i < 32; ++i) {
		snprintf(path, sizeof(path), "/dev/input/event%d", i);
		int fd = open(path, O_RDONLY);
		if (fd < 0)
			continue;

		unsigned long absbits[(ABS_MAX / BITS_PER_LONG) + 1];
		memset(absbits, 0, sizeof(absbits));
		if (ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absbits)), absbits) >= 0 &&
		    test_bit(absbits, ABS_MT_POSITION_X)) {
			struct input_absinfo ax, ay;
			ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &ax);
			ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay);
			t->fd = fd;
			t->min_x = ax.minimum;
			t->max_x = ax.maximum > ax.minimum ? ax.maximum : ax.minimum + 1;
			t->min_y = ay.minimum;
			t->max_y = ay.maximum > ay.minimum ? ay.maximum : ay.minimum + 1;
			// Grab the device exclusively so touches don't also reach the
			// Kindle framework (which would otherwise drive the home UI).
			ioctl(fd, EVIOCGRAB, (void *) 1);
			return true;
		}
		close(fd);
	}
	return false;
}

void touch_close(touch_t *t)
{
	if (t->fd >= 0)
		close(t->fd);
	t->fd = -1;
}

static int scale(int v, int lo, int hi, int out)
{
	if (v < lo)
		v = lo;
	if (v > hi)
		v = hi;
	return (int) ((long) (v - lo) * (out - 1) / (hi - lo));
}

bool touch_next(touch_t *t, touch_event_t *out)
{
	struct input_event ev;
	int rx = t->last_rx, ry = t->last_ry;
	bool up = false, down = false;

	for (;;) {
		ssize_t n = read(t->fd, &ev, sizeof(ev));
		if (n != (ssize_t) sizeof(ev))
			return false;

		if (ev.type == EV_ABS) {
			if (ev.code == ABS_MT_POSITION_X)
				rx = ev.value;
			else if (ev.code == ABS_MT_POSITION_Y)
				ry = ev.value;
			else if (ev.code == ABS_MT_TRACKING_ID)
				(ev.value == -1) ? (up = true) : (down = true);
		} else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
			ev.value ? (down = true) : (up = true);
		} else if (ev.type == EV_SYN &&
			   (ev.code == SYN_REPORT || ev.code == SYN_MT_REPORT)) {
			t->last_rx = rx;
			t->last_ry = ry;

			// Scale to the correct screen axis depending on swap, so the
			// landscape mapping is right (not scaled then swapped).
#if TOUCH_SWAP_XY
			int sx = scale(ry, t->min_y, t->max_y, (int) t->screen_w);
			int sy = scale(rx, t->min_x, t->max_x, (int) t->screen_h);
#else
			int sx = scale(rx, t->min_x, t->max_x, (int) t->screen_w);
			int sy = scale(ry, t->min_y, t->max_y, (int) t->screen_h);
#endif
#if TOUCH_FLIP_X
			sx = (int) t->screen_w - 1 - sx;
#endif
#if TOUCH_FLIP_Y
			sy = (int) t->screen_h - 1 - sy;
#endif
			out->x = sx;
			out->y = sy;
			out->type = up ? TOUCH_UP : (down ? TOUCH_DOWN : TOUCH_MOVE);
			return true;
		}
	}
}
