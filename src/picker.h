// Blocking full-screen folder browser.
#ifndef KFRAME_PICKER_H
#define KFRAME_PICKER_H

#include "app.h"
#include "buttons.h"
#include "eink.h"
#include "touch.h"

// Browse from start_dir. Lists sub-folders and the images in each folder.
// Returns 1 = folder chosen (abs path in out; if the user tapped a specific
// image its file name is put in out_img, else out_img is ""), 0 = cancelled,
// -1 = quit requested (power button).
int picker_run(eink_t *e, touch_t *tc, buttons_t *btn, const char *start_dir,
	       char *out, int out_sz, char *out_img, int out_img_sz);

#endif
