#include "slideshow.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

bool slideshow_is_image(const char *name)
{
	const char *dot = strrchr(name, '.');
	if (!dot)
		return false;
	static const char *const ext[] = {
		".jpg", ".jpeg", ".png", ".bmp", ".gif", ".tga", NULL
	};
	for (int i = 0; ext[i]; ++i)
		if (!strcasecmp(dot, ext[i]))
			return true;
	return false;
}

static int cmp_names(const void *a, const void *b)
{
	return strcasecmp((const char *) a, (const char *) b);
}

static void build_order(slideshow_t *s, bool shuffle)
{
	for (int i = 0; i < s->count; ++i)
		s->order[i] = i;
	if (shuffle) {
		// Fisher-Yates.
		for (int i = s->count - 1; i > 0; --i) {
			int j = rand() % (i + 1);
			int t = s->order[i];
			s->order[i] = s->order[j];
			s->order[j] = t;
		}
	}
}

int slideshow_load(slideshow_t *s, const char *dir, bool shuffle)
{
	memset(s, 0, sizeof(*s));
	snprintf(s->dir, sizeof(s->dir), "%s", dir);

	DIR *d = opendir(dir);
	if (!d)
		return 0;
	struct dirent *ent;
	while ((ent = readdir(d)) && s->count < MAX_IMAGES) {
		if (ent->d_name[0] == '.')
			continue;
		if (!slideshow_is_image(ent->d_name))
			continue;
		snprintf(s->names[s->count], sizeof(s->names[0]), "%s", ent->d_name);
		s->count++;
	}
	closedir(d);

	qsort(s->names, (size_t) s->count, sizeof(s->names[0]), cmp_names);
	srand((unsigned) time(NULL));
	build_order(s, shuffle);
	s->pos = 0;
	return s->count;
}

void slideshow_reshuffle(slideshow_t *s, bool shuffle)
{
	if (s->count <= 0)
		return;
	int cur = s->order[s->pos];
	build_order(s, shuffle);
	// Move the current image to the front so the view doesn't jump.
	for (int i = 0; i < s->count; ++i) {
		if (s->order[i] == cur) {
			int t = s->order[0];
			s->order[0] = s->order[i];
			s->order[i] = t;
			break;
		}
	}
	s->pos = 0;
}

bool slideshow_current_path(const slideshow_t *s, char *out, int out_sz)
{
	if (s->count <= 0)
		return false;
	snprintf(out, out_sz, "%s/%s", s->dir, s->names[s->order[s->pos]]);
	return true;
}

const char *slideshow_current_name(const slideshow_t *s)
{
	if (s->count <= 0)
		return "";
	return s->names[s->order[s->pos]];
}

void slideshow_seek(slideshow_t *s, const char *name)
{
	for (int i = 0; i < s->count; ++i)
		if (!strcmp(s->names[s->order[i]], name)) {
			s->pos = i;
			return;
		}
}

void slideshow_next(slideshow_t *s)
{
	if (s->count <= 0)
		return;
	s->pos = (s->pos + 1) % s->count;
}

void slideshow_prev(slideshow_t *s)
{
	if (s->count <= 0)
		return;
	s->pos = (s->pos - 1 + s->count) % s->count;
}
