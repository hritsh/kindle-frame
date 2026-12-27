#include "exif.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Read an n-byte integer honoring the TIFF byte order.
static uint32_t rd(const uint8_t *p, int n, bool le)
{
	uint32_t v = 0;
	for (int i = 0; i < n; ++i) {
		int b = le ? p[i] : p[n - 1 - i];
		v |= (uint32_t) b << (8 * i);
	}
	return v;
}

// Copy the ASCII value of one IFD entry (offset eo) into out.
static bool copy_ascii(const uint8_t *tiff, int tlen, uint32_t eo, bool le,
		       char *out, int out_sz)
{
	const uint8_t *e = tiff + eo;
	uint32_t cnt = rd(e + 4, 4, le);
	uint32_t vo = (cnt <= 4) ? (eo + 8) : rd(e + 8, 4, le);
	if (cnt == 0 || vo + cnt > (uint32_t) tlen)
		return false;
	int m = (int) (cnt < (uint32_t) out_sz ? cnt : (uint32_t) out_sz - 1);
	memcpy(out, tiff + vo, (size_t) m);
	out[m] = '\0';
	return true;
}

// EXIF "YYYY:MM:DD HH:MM:SS" -> "YYYY-MM-DD HH:MM".
static bool reformat(const char *raw, char *out, int out_sz)
{
	if (strlen(raw) < 16 || raw[4] != ':' || raw[7] != ':')
		return false;
	snprintf(out, out_sz, "%.4s-%.2s-%.2s %.2s:%.2s",
		 raw, raw + 5, raw + 8, raw + 11, raw + 14);
	return true;
}

static int orient_to_deg(int o)
{
	switch (o) {
	case 3: case 4: return 180;
	case 5: case 6: return 90;
	case 7: case 8: return 270;
	default:        return 0;   // 1, 2, unknown
	}
}

// Scan one IFD; returns the Exif sub-IFD pointer (tag 0x8769) if present, and
// records orientation (0x0112) and the IFD0 DateTime (0x0132) when found.
static uint32_t scan_ifd0(const uint8_t *tiff, int tlen, uint32_t off, bool le,
			  int *orient, char *dt0, int dt0_sz)
{
	uint32_t sub = 0;
	if (off + 2 > (uint32_t) tlen)
		return 0;
	int n = (int) rd(tiff + off, 2, le);
	for (int i = 0; i < n; ++i) {
		uint32_t eo = off + 2 + (uint32_t) i * 12;
		if (eo + 12 > (uint32_t) tlen)
			break;
		const uint8_t *e = tiff + eo;
		uint16_t tag = (uint16_t) rd(e, 2, le);
		if (tag == 0x8769)
			sub = rd(e + 8, 4, le);
		else if (tag == 0x0112 && orient)
			*orient = orient_to_deg((int) rd(e + 8, 2, le));
		else if (tag == 0x0132 && dt0)
			copy_ascii(tiff, tlen, eo, le, dt0, dt0_sz);
	}
	return sub;
}

static bool find_datetime_original(const uint8_t *tiff, int tlen, uint32_t sub,
				   bool le, char *out, int out_sz)
{
	if (sub + 2 > (uint32_t) tlen)
		return false;
	int n = (int) rd(tiff + sub, 2, le);
	for (int i = 0; i < n; ++i) {
		uint32_t eo = sub + 2 + (uint32_t) i * 12;
		if (eo + 12 > (uint32_t) tlen)
			break;
		if (rd(tiff + eo, 2, le) == 0x9003)
			return copy_ascii(tiff, tlen, eo, le, out, out_sz);
	}
	return false;
}

static bool parse_exif(const uint8_t *seg, int len, char *dt, int dt_sz, int *orient)
{
	if (len < 14 || memcmp(seg, "Exif\0\0", 6) != 0)
		return false;
	const uint8_t *tiff = seg + 6;
	int tlen = len - 6;
	if (!((tiff[0] == 'I' || tiff[0] == 'M') && tiff[0] == tiff[1]))
		return false;
	bool le = (tiff[0] == 'I');
	uint32_t ifd0 = rd(tiff + 4, 4, le);

	char dt0[32] = { 0 };
	uint32_t sub = scan_ifd0(tiff, tlen, ifd0, le, orient, dt0, sizeof(dt0));
	if (dt) {
		char raw[32] = { 0 };
		if (sub && find_datetime_original(tiff, tlen, sub, le, raw, sizeof(raw)))
			reformat(raw, dt, dt_sz);
		else if (dt0[0])
			reformat(dt0, dt, dt_sz);
	}
	return true;
}

bool exif_read(const char *path, char *dt, int dt_sz, int *orient_deg)
{
	if (dt) dt[0] = '\0';
	if (orient_deg) *orient_deg = 0;

	FILE *f = fopen(path, "rb");
	if (!f)
		return false;
	int c0 = fgetc(f), c1 = fgetc(f);
	if (c0 != 0xFF || c1 != 0xD8) { fclose(f); return false; }  // not JPEG

	bool found = false;
	for (;;) {
		int m0 = fgetc(f), m1 = fgetc(f);
		if (m0 != 0xFF || m1 == EOF)
			break;
		if (m1 == 0xD9 || m1 == 0xDA)  // EOI / start of scan
			break;
		int hi = fgetc(f), lo = fgetc(f);
		if (hi == EOF || lo == EOF)
			break;
		int len = (hi << 8) | lo;
		if (len < 2)
			break;
		int seglen = len - 2;
		if (m1 == 0xE1) {  // APP1 = EXIF
			uint8_t *seg = malloc((size_t) seglen);
			if (seg && fread(seg, 1, (size_t) seglen, f) == (size_t) seglen)
				found = parse_exif(seg, seglen, dt, dt_sz, orient_deg);
			free(seg);
			break;
		}
		fseek(f, seglen, SEEK_CUR);
	}
	fclose(f);
	return found;
}
