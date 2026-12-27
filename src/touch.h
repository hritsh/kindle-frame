// Raw multitouch reader for the Kindle's evdev touchscreen.
#ifndef DRAWMORE_TOUCH_H
#define DRAWMORE_TOUCH_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
	TOUCH_DOWN,  // first contact of a stroke
	TOUCH_MOVE,  // contact dragging
	TOUCH_UP,    // contact lifted
} touch_phase_t;

typedef struct {
	touch_phase_t type;
	int           x, y;  // in screen pixels
} touch_event_t;

typedef struct {
	int      fd;
	uint32_t screen_w, screen_h;
	int      min_x, max_x, min_y, max_y;  // raw axis ranges from the driver
	int      last_rx, last_ry;            // last raw coords seen
} touch_t;

// Auto-detects the touchscreen under /dev/input and reads its axis ranges.
bool touch_open(touch_t *t, uint32_t screen_w, uint32_t screen_h);
void touch_close(touch_t *t);

// Blocks until a complete event frame arrives. Returns false on read error.
bool touch_next(touch_t *t, touch_event_t *out);

// The underlying evdev fd, for poll()/select() in the caller's loop.
static inline int touch_fd(const touch_t *t) { return t->fd; }

#endif
