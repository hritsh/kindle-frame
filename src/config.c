#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

void config_defaults(config_t *c)
{
	memset(c, 0, sizeof(*c));
	c->last_dir[0] = '\0';
	c->duration_idx = 1;   // 5s
	c->shuffle = true;
	c->transition = TRANS_WIPE;
	c->render = REND_PIXELS;
	c->brightness = 0;
	c->contrast = 0;
	c->shades = 6;
	c->fit = FIT_STRETCH;
	c->rotate = 0;
	c->stamp = true;
	c->light = 0;    // Off
}

static int clampi(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

void config_load(config_t *c)
{
	config_defaults(c);
	FILE *f = fopen(CFG_PATH, "r");
	if (!f)
		return;
	char line[PATH_MAX_LEN + 64];
	while (fgets(line, sizeof(line), f)) {
		char *eq = strchr(line, '=');
		if (!eq)
			continue;
		*eq = '\0';
		char *key = line, *val = eq + 1;
		// strip trailing newline
		val[strcspn(val, "\r\n")] = '\0';
		if (!strcmp(key, "last_dir"))
			snprintf(c->last_dir, sizeof(c->last_dir), "%s", val);
		else if (!strcmp(key, "duration_idx"))
			c->duration_idx = clampi(atoi(val), 0, N_DURATIONS - 1);
		else if (!strcmp(key, "shuffle"))
			c->shuffle = atoi(val) != 0;
		else if (!strcmp(key, "transition"))
			c->transition = clampi(atoi(val), 0, N_TRANS - 1);
		else if (!strcmp(key, "render"))
			c->render = clampi(atoi(val), 0, N_REND - 1);
		else if (!strcmp(key, "brightness"))
			c->brightness = clampi(atoi(val), -100, 100);
		else if (!strcmp(key, "contrast"))
			c->contrast = clampi(atoi(val), -100, 100);
		else if (!strcmp(key, "shades"))
			c->shades = clampi(atoi(val), SHADES_MIN, SHADES_MAX);
		else if (!strcmp(key, "fit"))
			c->fit = clampi(atoi(val), 0, N_FIT - 1);
		else if (!strcmp(key, "rotate"))
			c->rotate = (atoi(val) / 90 % 4) * 90;
		else if (!strcmp(key, "stamp"))
			c->stamp = atoi(val) != 0;
		else if (!strcmp(key, "light"))
			c->light = clampi(atoi(val), 0, N_LIGHT - 1);
	}
	fclose(f);
}

bool config_save(const config_t *c)
{
	mkdir(CFG_DIR, 0755);
	FILE *f = fopen(CFG_PATH, "w");
	if (!f)
		return false;
	fprintf(f, "last_dir=%s\n", c->last_dir);
	fprintf(f, "duration_idx=%d\n", c->duration_idx);
	fprintf(f, "shuffle=%d\n", c->shuffle ? 1 : 0);
	fprintf(f, "transition=%d\n", c->transition);
	fprintf(f, "render=%d\n", c->render);
	fprintf(f, "brightness=%d\n", c->brightness);
	fprintf(f, "contrast=%d\n", c->contrast);
	fprintf(f, "shades=%d\n", c->shades);
	fprintf(f, "fit=%d\n", c->fit);
	fprintf(f, "rotate=%d\n", c->rotate);
	fprintf(f, "stamp=%d\n", c->stamp ? 1 : 0);
	fprintf(f, "light=%d\n", c->light);
	fclose(f);
	return true;
}
