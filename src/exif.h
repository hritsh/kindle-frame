// Minimal EXIF reader: capture date/time + orientation from a JPEG.
#ifndef KFRAME_EXIF_H
#define KFRAME_EXIF_H

#include <stdbool.h>

// Parse `path`'s EXIF. On success writes the capture time to `dt` as
// "YYYY-MM-DD HH:MM" (empty if absent) and the CW rotation the image needs to
// display upright to *orient_deg (0/90/180/270). Returns true if an EXIF block
// was found. `dt` may be NULL; `orient_deg` may be NULL.
bool exif_read(const char *path, char *dt, int dt_sz, int *orient_deg);

#endif
