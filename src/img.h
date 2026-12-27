// Image decode + grayscale processing pipeline.
#ifndef KFRAME_IMG_H
#define KFRAME_IMG_H

#include "app.h"

typedef struct {
	int  src_w, src_h;  // decoded (post-rotate) dimensions
	bool portrait;      // src_h > src_w
	bool has_dt;        // EXIF capture time present
	char dt[24];        // "YYYY-MM-DD HH:MM"
} img_info_t;

// Decode `path`, apply cfg (rotate/fit/adjust/render/posterize/dither) and
// write the result into the full-frame grayscale buffer `out` (screen_w*
// screen_h, white letterbox). Fills *info (may be NULL). Returns false if the
// image can't be decoded.
bool img_render(const char *path, const config_t *cfg,
		uint8_t *out, int screen_w, int screen_h, img_info_t *info);

#endif
