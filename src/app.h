// Kindle Frame - shared constants, enums, and the preferences struct.
#ifndef KFRAME_APP_H
#define KFRAME_APP_H

#include <stdbool.h>
#include <stdint.h>

// Grayscale luminance: 0 = black, 255 = white.
#define INK   0x00u
#define PAPER 0xFFu

// Where prefs + the default-folder pointer live, and the fallback slideshow dir.
#define CFG_DIR      "/mnt/us/kindle-frame"
#define CFG_PATH     "/mnt/us/kindle-frame/config"
#define DEFAULT_DIR  "/mnt/us/photos"

#define PATH_MAX_LEN 512
#define MAX_IMAGES   4096   // images tracked per folder

// --- overlay layout (portrait) ---
// Top bar: caption strip + one row of big icon buttons.
#define CAPTION_H   56
#define TOPICON_H   132
#define TOPBAR_H    (CAPTION_H + TOPICON_H)
#define TOP_ICONS   7      // folder prev next play shuffle lock exit

// Bottom panel: style row, 3 sliders, toggle row (single source of truth: prow).
#define PROW_H      92
#define PANEL_ROWS  5
#define BOTBAR_H    (PANEL_ROWS * PROW_H)
#define N_STYLE_CELLS  6   // style row buttons (== N_REND)
#define N_TOGGLE_CELLS 7   // fit rotate speed effect light stamp reset

// Frontlight levels cycled by the Light toggle. The Voyage's flIntensity maxes
// out at 24, so these are Off / Low / Med / High on that scale.
static const int LIGHTS[] = { 0, 3, 10, 24 };
#define N_LIGHT ((int) (sizeof(LIGHTS) / sizeof(LIGHTS[0])))
static const char *const LIGHT_NAMES[] = { "Off", "Low", "Med", "High" };

// Slideshow frame durations (seconds); 0 = infinite (no auto-advance).
static const int DURATIONS[] = { 3, 5, 10, 0 };
#define N_DURATIONS ((int) (sizeof(DURATIONS) / sizeof(DURATIONS[0])))

// User-cyclable transitions come first; TRANS_NONE is an internal "just show it".
typedef enum { TRANS_FLASH, TRANS_WIPE, TRANS_NONE, N_TRANS } transition_t;
#define N_TRANS_SEL 2   // only Flash / Wipe are user-selectable
static const char *const TRANS_NAMES[] = { "Flash", "Wipe", "None" };

// Artistic render modes applied to the grayscale image.
typedef enum {
	REND_NORMAL, REND_POSTER, REND_SKETCH, REND_DOTMATRIX, REND_PIXELS,
	REND_DUOTONE,
	N_REND
} render_t;
static const char *const REND_NAMES[] = {
	"Normal", "Poster", "Sketch", "Dots", "Pixels", "Duotone"
};

// Tone-mapping dither, chosen internally per render mode (no user control).
typedef enum { DITHER_OFF, DITHER_FS, DITHER_ORDERED } dither_t;

typedef enum { FIT_FIT, FIT_FILL, FIT_STRETCH, N_FIT } fit_t;
static const char *const FIT_NAMES[] = { "Fit", "Fill", "Stretch" };

#define SHADES_MIN 2
#define SHADES_MAX 16

// Persisted preferences.
typedef struct {
	char last_dir[PATH_MAX_LEN];  // folder to reopen on launch ("" = none)
	int  duration_idx;            // index into DURATIONS
	bool shuffle;
	int  transition;              // transition_t (Flash/Wipe)
	int  render;                  // render_t
	int  brightness;              // -100..100
	int  contrast;                // -100..100
	int  shades;                  // SHADES_MIN..SHADES_MAX
	int  fit;                     // fit_t
	int  rotate;                  // 0/90/180/270
	bool stamp;                   // bake the capture-date stamp onto photos
	int  light;                   // frontlight level index, -1 = system default
} config_t;

typedef struct { int x, y, w, h; } rect_t;

static inline bool pt_in(rect_t r, int x, int y)
{
	return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

#endif
