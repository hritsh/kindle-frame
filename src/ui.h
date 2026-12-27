// Overlay UI: caption strip, top slideshow bar, bottom adjustment bar.
#ifndef KFRAME_UI_H
#define KFRAME_UI_H

#include "app.h"
#include "eink.h"

typedef enum {
	UA_NONE,
	// top bar icons
	UA_FOLDER, UA_PREV, UA_NEXT, UA_PLAYPAUSE, UA_SHUFFLE, UA_LOCK, UA_EXIT,
	// bottom sliders (new value returned via *val)
	UA_BRIGHTNESS, UA_CONTRAST, UA_SHADES,
	// bottom toggles (cycle to next)
	UA_FIT, UA_ROTATE, UA_DURATION, UA_TRANSITION, UA_LIGHT, UA_STAMP, UA_RESET,
	// style-preset buttons (chosen render index returned via *val)
	UA_STYLE,
} ui_action_t;

// Rects of the top and bottom overlays (for refresh + re-blit on hide).
rect_t ui_top_rect(const eink_t *e);
rect_t ui_bot_rect(const eink_t *e);

// Draw the caption strip + both bars over the framebuffer. Does NOT refresh.
// `portrait` drives the orientation indicator; `batt` is a 0-100 percentage
// (negative = unknown, hides the readout).
void ui_draw_bars(eink_t *e, const config_t *cfg, const char *name,
		  int idx, int count, bool playing, bool portrait, int batt);

// Draw a retro frame border around the whole screen (used for the lock view).
// Does NOT refresh the panel.
void ui_draw_frame(eink_t *e);

// Hit-test a tap while the bars are shown. For slider actions, *val holds the
// new value; for toggles/others it's unused. Returns UA_NONE if the tap missed
// every control (caller may then just hide the bars).
ui_action_t ui_hit(const eink_t *e, const config_t *cfg, int x, int y, int *val);

// A tap on the bare image (bars hidden): left third = prev, right third = next,
// middle = show bars. Returns UA_PREV / UA_NEXT / UA_NONE.
ui_action_t ui_image_tap(const eink_t *e, int x, int y);

// Small centered modal message (e.g. "no images"). Does its own full refresh.
void ui_toast(eink_t *e, const char *line1, const char *line2);

#endif
