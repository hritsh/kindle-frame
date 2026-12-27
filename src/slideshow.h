// Slideshow playlist: scans a folder for images and tracks position.
#ifndef KFRAME_SLIDESHOW_H
#define KFRAME_SLIDESHOW_H

#include "app.h"

typedef struct {
	char  dir[PATH_MAX_LEN];
	char  names[MAX_IMAGES][256];  // file names (not full paths), sorted
	int   order[MAX_IMAGES];       // playback order (identity or shuffled)
	int   count;                   // number of images found
	int   pos;                     // index into order[]
} slideshow_t;

// Scan dir for supported image files. Returns image count (0 = none/empty).
// Resets position to 0 and applies shuffle if requested.
int slideshow_load(slideshow_t *s, const char *dir, bool shuffle);

// Re-derive the order[] array (identity or a fresh shuffle), keeping the
// currently shown image as the new first frame.
void slideshow_reshuffle(slideshow_t *s, bool shuffle);

// Full path of the current image into out. Returns false if the show is empty.
bool slideshow_current_path(const slideshow_t *s, char *out, int out_sz);
const char *slideshow_current_name(const slideshow_t *s);

void slideshow_next(slideshow_t *s);
void slideshow_prev(slideshow_t *s);

// Jump to the image with the given file name, if present. No-op otherwise.
void slideshow_seek(slideshow_t *s, const char *name);

// True if the file name has a supported image extension.
bool slideshow_is_image(const char *name);

#endif
