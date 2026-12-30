#ifndef TIMING_H
#define TIMING_H

#include <stdint.h>

typedef struct { int hz, h, hfp, hs, hbp, v, vfp, vs, vbp, interlaced; } Mode;
typedef struct { uint8_t m0, m1, c0, c1, ce; uint32_t k; } Pll;

// The largest picture a 15 kHz signal carries dot for dot.
enum { PICTURE_W = 1180, PICTURE_H = 576 };
enum { P_AUTO, P_SNES, P_MD, P_PCE, P_NEOGEO, P_CPS, P_CPS3, P_PSX, P_60, P_50, PROFILES };
enum { FROM_NOWHERE, FROM_MEASURE, FROM_TABLE, FROM_ESTIMATE, FROM_USER };

extern const char *const profile_names[PROFILES];

int mode_htotal(const Mode *m);
int mode_vtotal(const Mode *m);
double mode_refresh(const Mode *m);
int mode_same(const Mode *a, const Mode *b);
int mode_valid(const Mode *m);
Pll mode_pll(const Mode *m);

// 0 when the picture does not fit
int profile_mode(int profile, int w, int h, int pal, Mode *m);
int turned_mode(int profile, int w, int h, Mode *m); // the generic ones, for a picture on its side
int core_profile(const char *core); // P_AUTO when unknown
int pal_game(const char *core, const char *title, int h);
int measured_size(const char *text, int w, int h); // the picture is the core's, not a scaled one
int measured_mode(const char *text, int w, int h, Mode *m);
// where the raster comes from; FROM_NOWHERE when the core cannot show it
int auto_mode(const char *core, const char *measured, int w, int h, int pal, Mode *m);

#endif
