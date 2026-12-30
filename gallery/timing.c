// Rasters for the pictures: what Main measured, what the core is known to
// send, or an estimate from the size.
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "timing.h"

int mode_htotal(const Mode *m) { return m->h + m->hfp + m->hs + m->hbp; }
int mode_vtotal(const Mode *m) { return m->v + m->vfp + m->vs + m->vbp; }

double mode_refresh(const Mode *m)
{
	return (double)m->hz / mode_htotal(m) / mode_vtotal(m) * (m->interlaced ? 2 : 1);
}

int mode_same(const Mode *a, const Mode *b)
{
	return a->hz == b->hz && a->h == b->h && a->hfp == b->hfp && a->hs == b->hs && a->hbp == b->hbp &&
		a->v == b->v && a->vfp == b->vfp && a->vs == b->vs && a->vbp == b->vbp && a->interlaced == b->interlaced;
}

// The limits of the core with its 15 kHz lock (rtl/shots_mailbox.sv).
int mode_valid(const Mode *m)
{
	int total = mode_htotal(m);
	return m->h > 0 && m->v > 0 && m->h <= PICTURE_W && m->v <= PICTURE_H && total < 1600 && m->hz <= 25000000 &&
		m->hfp > 0 && m->hs > 0 && m->hbp > 0 && m->vfp > 0 && m->vs > 0 && m->vbp > 0 &&
		m->hz >= total * 14000 && m->hz <= total * 17000;
}

// A raster of the given clock and totals with the picture where televisions
// expect its centre: 35.7 us after the line sync, and 138 lines (NTSC) or 166
// (PAL) after the frame's.
static int centred(Mode *m, int w, int h, int hz, int htotal, int vtotal, int interlaced)
{
	int k = interlaced ? 2 : 1;
	int pal = vtotal / k > 290;
	m->hz = hz;
	m->h = w;
	m->hs = (int)lround(hz * 4.7e-6);
	m->hbp = (int)lround(hz * 35.7e-6 - w / 2.0) - m->hs;
	m->hfp = htotal - w - m->hs - m->hbp;
	if (m->hfp < 2) { m->hbp -= 2 - m->hfp; m->hfp = 2; }
	m->v = h;
	m->vs = 3 * k;
	m->vbp = (pal ? 163 : 135) * k - h / 2;
	m->vfp = vtotal - h - m->vs - m->vbp;
	if (m->vfp < 1) { m->vbp -= 1 - m->vfp; m->vfp = 1; }
	m->interlaced = interlaced;
	return mode_valid(m);
}

// A picture turned on its side, 3:4 on a 4:3 screen: its width follows from the
// lines it takes, as far as the clock goes. Up to 256 lines fit a frame of 262,
// as arcades did.
int turned_mode(int profile, int w, int h, Mode *m)
{
	int pal = profile == P_50, k = h > (pal ? 300 : 256) ? 2 : 1, lines = (pal ? 288 : 240) * k;
	if ((profile != P_60 && !pal) || (k == 2 && h > lines)) return 0;
	double line = pal ? 15625 : 15734.27;
	int total = (int)lround(w / (47.7e-6 * h / lines * 9 / 16) / line), most = (int)(24.95e6 / line);
	if (total > most) total = most;
	return centred(m, w, h, (int)lround(total * line), total, (pal ? 312 : 262) * k + k - 1, k == 2);
}

// Unknown source: the picture gets the width a 320-dot console has.
static int estimate(Mode *m, int w, int h, int pal)
{
	double line = pal ? 15625 : 15734.27;
	int total = (int)lround(w / 47.7e-6 / line);
	int hz = (int)lround(total * line);
	if (h <= (pal ? 300 : 250)) return centred(m, w, h, hz, total, pal ? 312 : 262, 0);
	return centred(m, w, h, hz, total, pal ? 625 : 525, 1);
}

const char *const profile_names[PROFILES] = {
	"Auto", "SNES / NES", "Mega Drive", "PC Engine", "Neo Geo", "CPS-1 / 2", "CPS-3", "PlayStation", "Generic 60 Hz", "Generic 50 Hz",
};

int profile_mode(int profile, int w, int h, int pal, Mode *m)
{
	int il = h > (pal ? 300 : 256);
	switch (profile) {
	case P_SNES:
		if (w <= 300) return centred(m, w, h, pal ? 5320342 : 5369318, 341, pal ? il ? 625 : 312 : il ? 525 : 262, il);
		if (w >= 480 && w <= 540) return centred(m, w, h, pal ? 10640684 : 10738636, 682, pal ? il ? 625 : 312 : il ? 525 : 262, il);
		return 0;
	case P_MD: // the line is 3420 clocks of 53.693175 MHz, 53.203424 in Europe
		if (w <= 300) return centred(m, w, h, pal ? 5320342 : 5369318, 342, pal ? il ? 625 : 313 : il ? 525 : 262, il);
		if (w <= 350) return centred(m, w, h, pal ? 6642650 : 6703797, 427, pal ? il ? 625 : 313 : il ? 525 : 262, il);
		return 0;
	case P_PCE:
		if (w <= 300) return centred(m, w, h, 5369318, 341, 263, 0) && !il;
		if (w <= 400) return centred(m, w, h, 7159091, 455, 263, 0) && !il;
		if (w >= 480 && w <= 580) return centred(m, w, h, 10738636, 682, 263, 0) && !il;
		return 0;
	case P_NEOGEO:
		return w >= 300 && w <= 330 && !il && centred(m, w, h, 6000000, 384, 264, 0);
	case P_CPS:
		return w == 384 && h == 224 && centred(m, w, h, 8000000, 512, 262, 0);
	case P_CPS3:
		return w >= 370 && w <= 500 && !il && centred(m, w, h, 8590900, 546, 264, 0);
	case P_PSX: { // 3413 clocks of 53.693175 MHz, 3406 of 53.203425 in Europe, divided by the mode
		int d = w <= 280 ? 10 : w <= 340 ? 8 : w <= 400 ? 7 : w <= 540 ? 5 : 4;
		return centred(m, w, h, (int)lround((pal ? 53203425.0 : 53693175.0) / d), (int)lround((pal ? 3406.0 : 3413.0) / d),
			pal ? il ? 625 : 314 : il ? 525 : 263, il);
	}
	case P_60: return h <= 480 && estimate(m, w, h, 0);
	case P_50: return estimate(m, w, h, 1);
	}
	return 0;
}

static int starts(const char *s, const char *prefix) { return !strncasecmp(s, prefix, strlen(prefix)); }

int core_profile(const char *core)
{
	static const struct { const char *prefix; int profile; } known[] = {
		{ "SNES", P_SNES }, { "NES", P_SNES }, { "MegaDrive", P_MD }, { "Genesis", P_MD }, { "MegaCD", P_MD },
		{ "S32X", P_MD }, { "SMS", P_MD }, { "TGFX16", P_PCE }, { "TurboGrafx16", P_PCE }, { "NEOGEO", P_NEOGEO },
		{ "PSX", P_PSX }, { "sfiii", P_CPS3 }, { "jojo", P_CPS3 }, { "redearth", P_CPS3 }, { "warzard", P_CPS3 },
		// arcade sets by the start of their name
		{ "sf2", P_CPS }, { "ssf2", P_CPS }, { "hsf2", P_CPS }, { "sfa", P_CPS }, { "sfz", P_CPS }, { "ffight", P_CPS },
		{ "ghouls", P_CPS }, { "strider", P_CPS }, { "dino", P_CPS }, { "punisher", P_CPS }, { "wof", P_CPS },
		{ "captcomm", P_CPS }, { "knights", P_CPS }, { "slammast", P_CPS }, { "ddtod", P_CPS }, { "ddsom", P_CPS },
		{ "avsp", P_CPS }, { "xmcota", P_CPS }, { "xmvsf", P_CPS }, { "msh", P_CPS }, { "mvsc", P_CPS }, { "vsav", P_CPS },
		{ "vhunt2", P_CPS }, { "dstlk", P_CPS }, { "nwarr", P_CPS }, { "spf2t", P_CPS }, { "sgemf", P_CPS },
	};
	for (size_t i = 0; i < sizeof known / sizeof *known; i++)
		if (starts(core, known[i].prefix)) return known[i].profile;
	return P_AUTO;
}

// Whether the game ran at 50 Hz: by its lines, or by the region in its name for
// the cores that follow the game's own.
int pal_game(const char *core, const char *title, int h)
{
	static const char *const cores[] = { "SNES", "MegaDrive", "Genesis", "MegaCD", "S32X", "PSX", "Saturn", "N64" };
	static const char *const regions[] = { "(Europe", "(PAL", "(E)", "(Germany", "(France", "(Spain", "(Italy", "(UK", "(Australia",
		"(Sweden", "(Netherlands", "(Scandinavia" };
	int p = core_profile(core), follows = 0;
	if (h > 480 || (p == P_PSX && h > 240 && h <= 300) || (p == P_MD && (h == 240 || h == 480))) return 1;
	for (size_t i = 0; i < sizeof cores / sizeof *cores; i++) follows |= starts(core, cores[i]);
	if (!follows || strcasestr(title, "USA") || strcasestr(title, "(Japan") || strcasestr(title, "(World")) return 0;
	for (size_t i = 0; i < sizeof regions / sizeof *regions; i++) if (strcasestr(title, regions[i])) return 1;
	return 0;
}

// The number after a key of the PNG's "MiSTer" text, 0 without it.
static double number(const char *text, const char *key)
{
	double v = 0;
	for (const char *p = text; p && *p; p = strchr(p, ' ')) {
		while (*p == ' ') p++;
		if (starts(p, key)) sscanf(p + strlen(key), "%lf", &v);
	}
	return v;
}

int measured_size(const char *text, int w, int h) { return number(text, "width=") == w && number(text, "height=") == h; }

// The raster Main measured while the game ran, from the PNG's "MiSTer" text:
// htime, vtime and ptime count 100 MHz ticks (line, field, active part of the
// line), ctime video clocks over that part, de_h video clocks from the end of
// the sync to the first dot, de_v the line syncs between the end of the frame
// sync and the first line. The sync widths are not measured: 4.7 us, 3 lines.
int measured_mode(const char *text, int w, int h, Mode *m)
{
	double htime = number(text, "htime="), vtime = number(text, "vtime="), ptime = number(text, "ptime="), ctime = number(text, "ctime=");
	double de_h = number(text, "de_h="), de_v = number(text, "de_v=");
	if (!measured_size(text, w, h) || htime <= 0 || vtime <= 0 || ptime <= 0) return 0;
	int il = number(text, "interlaced=") != 0, k = il ? 2 : 1;
	int htotal = (int)lround(w * htime / ptime);
	double field = vtime / htime, lines = il ? round(field * 2) / 2 : round(field);
	int vtotal = il ? 2 * (int)field + 1 : (int)lines;
	int hz = (int)lround(htotal * lines * 1e8 / vtime);
	if (!centred(m, w, h, hz, htotal, vtotal, il)) return 0;
	if (de_h > 0 && ctime > 0) {
		m->hbp = (int)lround(de_h * w / ctime);
		if (m->hs > htotal - w - m->hbp - 1) m->hs = htotal - w - m->hbp - 1;
		m->hfp = htotal - w - m->hs - m->hbp;
	}
	int vbp = (int)de_v * k - (il ? 0 : 1);
	if (vbp > 0) {
		m->vbp = vbp;
		m->vfp = vtotal - h - m->vs - vbp;
	}
	return mode_valid(m);
}

int auto_mode(const char *core, const char *measured, int w, int h, int pal, Mode *m)
{
	if (measured && measured_mode(measured, w, h, m)) return FROM_MEASURE;
	int p = core_profile(core);
	if (p != P_AUTO && profile_mode(p, w, h, pal, m)) return FROM_TABLE;
	if (!pal && (h <= 256 || (h > 312 && h <= 480)) && profile_mode(P_60, w, h, 0, m)) return FROM_ESTIMATE;
	return profile_mode(P_50, w, h, 1, m) ? FROM_ESTIMATE : FROM_NOWHERE;
}

// The core's PLL: 50 MHz * M / C is the clock, divided by ce for the dots.
Pll mode_pll(const Mode *m)
{
	double mhz = m->hz / 1e6;
	int ce = mhz * 16 < 90 ? 16 : mhz * 12 < 90 ? 12 : mhz * 8 < 100 ? 8 : mhz * 6 < 100 ? 6 : 4;
	double out = mhz * ce, frac;
	int c = 1, mul;
	while (out * c < 400) c++;
	for (;; c++) {
		double vco = out * c;
		mul = (int)(vco / 50);
		frac = vco / 50 - mul;
		if (frac == 0 || (frac > 0.05 && frac < 0.95) || vco > 1500) break;
	}
	if (frac <= 0.05) frac = 0;
	else if (frac >= 0.95) { mul++; frac = 0; }
	return (Pll){ (uint8_t)((mul + 1) / 2), (uint8_t)(mul / 2), (uint8_t)((c + 1) / 2), (uint8_t)(c / 2), (uint8_t)ce,
		frac > 0 ? (uint32_t)(frac * 4294967296.0) : 1 };
}
