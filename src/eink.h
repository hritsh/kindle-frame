// Thin wrapper over FBInk: framebuffer drawing + explicit e-ink refreshes.
#ifndef DRAWMORE_EINK_H
#define DRAWMORE_EINK_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
	int      fbfd;         // framebuffer fd
	uint32_t w;            // effective screen width  (px)
	uint32_t h;            // effective screen height (px)
	int      font_w;       // scaled glyph cell width  (px)
	int      font_h;       // scaled glyph cell height (px)
} eink_t;

bool eink_init(eink_t *e);
void eink_close(eink_t *e);

// Write one grayscale pixel to the framebuffer. Does NOT refresh the panel.
void eink_pixel(eink_t *e, int x, int y, uint8_t gray);

// Fill a rectangle with a solid gray. Does NOT refresh the panel.
void eink_fill(eink_t *e, int x, int y, int w, int h, uint8_t gray);

// Blit a sub-rect of a full-frame grayscale buffer (stride fw) to the
// framebuffer. Does NOT refresh the panel.
void eink_blit(eink_t *e, const uint8_t *frame, int fw, int x, int y, int w, int h);

// Push a screen region to the panel.
//   fast=true  -> A2 waveform: ~120ms, B&W only, slight ghosting. Use for strokes.
//   fast=false -> GC16 waveform: ~450ms, full grayscale, clean. Use to de-ghost.
void eink_flush(eink_t *e, int x, int y, int w, int h, bool fast);

// Full-screen GC16 refresh with a black flash. Use to fully clear ghosting
// (e.g. on clear / page switch) — the "hard refresh".
void eink_flush_flash(eink_t *e);

// Draw black text at pixel (x,y) over whatever's there (transparent bg).
// Does NOT refresh the panel. Width of a glyph is e->font_w.
void eink_text(eink_t *e, int x, int y, const char *s);

// Same, but white glyphs (for labels over a black-filled button).
void eink_text_inv(eink_t *e, int x, int y, const char *s);

// Read the whole framebuffer back into a freshly malloc'd w*h grayscale
// buffer (caller frees). Used to screenshot the entire UI.
uint8_t *eink_capture(eink_t *e);

#endif
