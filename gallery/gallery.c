// MiSTerShots gallery: draws the screenshots of the SD card into the core's
// picture memory and has it show each one on its own raster.
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#include "fonts.h"
#include "timing.h"

enum { BG = 0x121216, FG = 0xECE8DC, MUTED = 0x9E9A92, DIM = 0x5C5A58, ACCENT = 0xFFD23F, BLACK = 0 };
enum { B_RIGHT = 1, B_LEFT = 2, B_DOWN = 4, B_UP = 8, B_OPEN = 16, B_BACK = 32, B_TIMING = 64, B_MENU = 128, B_PREV = 256, B_NEXT = 512,
	B_ARROWS = B_RIGHT | B_LEFT | B_DOWN | B_UP };
enum { THUMB_W = 132, THUMB_H = 50, COLS = 4, ROWS = 3, PAGE = COLS * ROWS, THUMBS_KEPT = 400 };
enum { PICTURE_MAX = PICTURE_W * PICTURE_H * 3 };
#ifndef VERSION
#define VERSION "not released"
#endif

static const char *shots_dir = "/media/fat/screenshots";
static const char *settings_path = "/media/fat/config/mistershots_timing.tsv";

static double now_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void *grow(void *p, int count, size_t size)
{
	if (count & (count - 1)) return p; // full only at powers of two
	p = realloc(p, (count ? count * 2 : 1) * size);
	if (!p) { perror("memory"); exit(1); }
	return p;
}

// ---------------------------------------------------------------- the core

typedef struct { int rejected, osd, active; uint16_t last, pad, frame; int key, key_count; } Status;

static uint8_t back[PICTURE_MAX]; // the picture being drawn
static uint16_t request;

#ifndef HOST
enum { PICTURE = 0xF8, BUFFER = 0x400000 };
static volatile uint8_t *core;
static int next_buffer;

static int core_running(void)
{
	char name[32] = "";
	FILE *f = fopen("/tmp/CORENAME", "r");
	if (f) { if (!fgets(name, sizeof name, f)) *name = 0; fclose(f); }
	return !strncmp(name, "MiSTerShots", 11);
}

static Status core_status(void)
{
	uint32_t a = *(volatile uint32_t *)(core + 0x40), b = *(volatile uint32_t *)(core + 0x44);
	return (Status){ a >> 16 & 1, a >> 17 & 1, a >> 18 & 1, (uint16_t)a, (uint16_t)b, (uint16_t)(b >> 16), a >> 21 & 0x1FF, (int)(a >> 30) };
}

// The memory belongs to whichever core is loaded: nothing is written unless
// this one is counting frames right now.
static int core_alive(void)
{
	uint16_t frame = core_status().frame;
	for (double end = now_ms() + 100; now_ms() < end; usleep(1000))
		if (core_status().frame != frame) return core_running();
	return 0;
}

static void command(const char *text)
{
	int f = open("/dev/MiSTer_cmd", O_WRONLY | O_NONBLOCK);
	if (f < 0) return;
	if (write(f, text, strlen(text)) < 0) perror("/dev/MiSTer_cmd");
	close(f);
}

static int core_start(void)
{
	if (!core_running()) {
		command("load_core /media/fat/Scripts/MiSTerShots/MiSTerShots.rbf\n");
		for (double end = now_ms() + 20000; !core_running(); usleep(100000))
			if (now_ms() > end) { fprintf(stderr, "the MiSTerShots core did not start\n"); return 0; }
		sleep(1);
	}
	int f = open("/dev/mem", O_RDWR | O_SYNC);
	void *p = f < 0 ? MAP_FAILED : mmap(0, 2 * BUFFER, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0x30000000);
	if (p == MAP_FAILED) { perror("/dev/mem"); return 0; }
	close(f);
	core = p;
	for (double end = now_ms() + 8000; !core_alive(); )
		if (now_ms() > end) { fprintf(stderr, "this MiSTerShots core does not support the gallery\n"); return 0; }
	return 1;
}

static void put32(int at, uint32_t v) { *(volatile uint32_t *)(core + at) = v; }

// Sends the picture and, with a mode, its raster and shape (width | height << 8,
// 0 for 4:3); 0 when the core refuses.
static int core_show(int w, int h, const Mode *mode, int shape)
{
	if (!core_alive()) return 0;
	uint32_t offset = next_buffer ? BUFFER : 0;
	const uint32_t *from = (const uint32_t *)back;
	volatile uint32_t *to = (volatile uint32_t *)(core + PICTURE + offset);
	for (int i = 0, n = (w * h * 3 + 3) / 4; i < n; i++) to[i] = from[i];
	if (mode) {
		Pll p = mode_pll(mode);
		put32(0x88, (uint32_t)mode->h | (uint32_t)mode->hfp << 16);
		put32(0x8C, (uint32_t)mode->hs | (uint32_t)mode->hbp << 16);
		put32(0x90, (uint32_t)mode->v | (uint32_t)mode->vfp << 16);
		put32(0x94, (uint32_t)mode->vs | (uint32_t)mode->vbp << 16);
		put32(0x98, (uint32_t)mode->hz);
		put32(0x9C, p.k);
		put32(0xA0, (uint32_t)p.m0 | (uint32_t)p.m1 << 8 | (uint32_t)p.c0 << 16 | (uint32_t)p.c1 << 24);
		put32(0xA4, (uint32_t)p.ce | (uint32_t)(mode->interlaced != 0) << 8 | (uint32_t)shape << 16);
	}
	request = (uint16_t)(core_status().last + 1);
	put32(0x84, offset | (mode ? 1u << 28 : 0));
	__sync_synchronize();
	put32(0x80, 0x53550000u | request);
	for (double end = now_ms() + 300; now_ms() < end; usleep(1000)) {
		Status s = core_status();
		if (s.last != request) continue;
		if (s.rejected) return 0;
		next_buffer ^= 1;
		return 1;
	}
	return 0;
}
#else // on the desk: commands on stdin, pictures to files
static Mode host_mode;
static int host_w, host_h, host_shape;
static uint8_t host_picture[PICTURE_MAX];
static uint16_t host_pad;
static int host_key, host_key_count;
static int core_running(void) { return 1; }
static int core_alive(void) { return 1; }
static int core_start(void) { return 1; }
static void command(const char *text) { printf("command: %s", text); }
static Status core_status(void) { return (Status){ 0, 0, 1, request, host_pad, 0, host_key, host_key_count }; }
static int core_show(int w, int h, const Mode *mode, int shape)
{
	if (mode) { if (!mode_valid(mode)) return 0; host_mode = *mode; host_shape = shape; }
	host_w = w; host_h = h;
	memcpy(host_picture, back, (size_t)(w * h * 3));
	return 1;
}
#endif

// ------------------------------------------------------------- screenshots

typedef struct {
	char *path;              // below shots_dir
	const char *file;        // its last part
	char *core, *title;
	char *measured;          // Main's timing text, or none
	char date[9];            // yyyymmdd
	char order[24];          // sorts by time
	int w, h;
	int turn;                // quarters clockwise the picture is shown turned by
	uint8_t *thumb;          // THUMB_W x THUMB_H, BGR
	int tried, dark;
	unsigned used;
} Shot;

typedef struct { char *core, *title; int *shot, count, dated; } Group;

static Shot *shots;
static int shot_count, left_out; // shown, and not raw
static Group *groups;
static int group_count;

static int digits(const char *s, int n) { for (int i = 0; i < n; i++) if (!isdigit((unsigned char)s[i])) return 0; return 1; }

static const char *nice_date(const char *d)
{
	static char out[16];
	static const char *const month[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	int m = (d[4] - '0') * 10 + d[5] - '0';
	if (m < 1 || m > 12) return "no date";
	snprintf(out, sizeof out, "%d %s %.4s", atoi(d + 6), month[m - 1], d);
	return out;
}

// Main's text tells a raw picture from one at the video output's size; without
// it only the size can, and the PC core alone draws as large as an output.
static int raw_size(const char *core, int w, int h, const char *measured)
{
	if (w < 64 || h < 64 || w > 4096 || h > 4096) return 0;
	if (measured) return measured_size(measured, w, h);
	if (h < 720 && w <= PICTURE_W) return 1;
	return !strcmp(core, "ao486") && ((w == 1024 && h == 768) || (w == 1152 && h == 864) || (w == 1280 && h == 1024) || (w == 1600 && h == 1200));
}

static void add_shot(const char *path, const char *core, const char *file)
{
	char full[1024];
	snprintf(full, sizeof full, "%s/%s", shots_dir, path);
	FILE *f = fopen(full, "rb");
	if (!f) return;
	uint8_t head[600];
	size_t n = fread(head, 1, sizeof head, f);
	fclose(f);
	if (n < 45 || memcmp(head, "\x89PNG\r\n\x1a\n", 8) || memcmp(head + 12, "IHDR", 4)) return;
	int w = head[16] << 24 | head[17] << 16 | head[18] << 8 | head[19], h = head[20] << 24 | head[21] << 16 | head[22] << 8 | head[23];
	char *measured = 0;
	size_t len = (size_t)head[33] << 24 | head[34] << 16 | head[35] << 8 | head[36];
	if (!memcmp(head + 37, "tEXtMiSTer", 11) && len < 400 && 41 + len <= n)
		measured = strndup((char *)head + 48, len - 7);
	if (!raw_size(core, w, h, measured)) {
		left_out++;
		printf("left out: %s %dx%d\n", path, w, h);
		free(measured);
		return;
	}

	Shot s = { .path = strdup(path), .core = strdup(*core ? core : "No core"), .measured = measured, .w = w, .h = h };
	s.file = strrchr(s.path, '/') ? strrchr(s.path, '/') + 1 : s.path;
	const char *name = file;
	if (strlen(file) > 16 && digits(file, 8) && file[8] == '_' && digits(file + 9, 6) && file[15] == '-') {
		snprintf(s.date, sizeof s.date, "%.8s", file);
		snprintf(s.order, sizeof s.order, "%.15s", file);
		name = file + 16;
	} else {
		for (const char *p = file; !*s.date && strlen(p) >= 8; p++)
			if (!strncmp(p, "20", 2) && digits(p, 8)) snprintf(s.date, sizeof s.date, "%.8s", p);
		struct stat st;
		if (!stat(full, &st)) {
			struct tm tm;
			localtime_r(&st.st_mtime, &tm);
			char date[16];
			strftime(date, sizeof date, "%Y%m%d", &tm);
			if (!*s.date) snprintf(s.date, sizeof s.date, "%.8s", date);
			strftime(date, sizeof date, "%H%M%S", &tm);
			snprintf(s.order, sizeof s.order, "%s_%s", s.date, date);
		}
	}
	// "screen" is what Main writes when it does not know the game
	s.title = !*core || !strncasecmp(name, "screen", 6) ? strdup("") : strndup(name, strlen(name) - 4);
	shots = grow(shots, shot_count, sizeof *shots);
	shots[shot_count++] = s;
}

static void scan(const char *dir, const char *core, int depth)
{
	char full[1024];
	snprintf(full, sizeof full, "%s/%s", shots_dir, dir);
	DIR *d = opendir(full);
	if (!d) return;
	for (struct dirent *e; (e = readdir(d)); ) {
		if (e->d_name[0] == '.') continue;
		char path[1024];
		if ((size_t)snprintf(path, sizeof path, "%s%s%s", dir, *dir ? "/" : "", e->d_name) >= sizeof path) continue;
		size_t n = strlen(e->d_name);
		if (n > 4 && !strcasecmp(e->d_name + n - 4, ".png")) add_shot(path, core, e->d_name);
		else if (depth < 3 && e->d_type != DT_REG && strcmp(e->d_name, "MENU") && strcmp(e->d_name, "MiSTerShots"))
			scan(path, *core ? core : e->d_name, depth + 1);
	}
	closedir(d);
}

static int newest_first(const void *a, const void *b)
{
	const Shot *x = a, *y = b;
	int c = strcmp(y->order, x->order);
	return c ? c : strcmp(y->path, x->path);
}

static void make_groups(void)
{
	qsort(shots, (size_t)shot_count, sizeof *shots, newest_first);
	for (int i = 0; i < shot_count; i++) {
		int dated = !*shots[i].title;
		const char *title = dated ? shots[i].date : shots[i].title;
		int g = 0;
		while (g < group_count && (groups[g].dated != dated || strcmp(groups[g].title, title) || strcmp(groups[g].core, shots[i].core))) g++;
		if (g == group_count) {
			groups = grow(groups, group_count, sizeof *groups);
			groups[group_count++] = (Group){ shots[i].core, strdup(title), 0, 0, dated };
		}
		groups[g].shot = grow(groups[g].shot, groups[g].count, sizeof(int));
		groups[g].shot[groups[g].count++] = i;
	}
}

static const char *group_name(const Group *g) { return g->dated ? nice_date(g->title) : g->title; }

// ------------------------------------------------------------------ thumbs

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t work = PTHREAD_COND_INITIALIZER;
static int wanted[64], wanted_count, thumbs_kept, thumbs_new;
static unsigned tick;

// Averages a row or column of bytes, step apart, down to fewer.
static void shrink(uint8_t *p, int from, int to, int step)
{
	float ratio = (float)from / to;
	for (int i = 0; i < to; i++) {
		float a = i * ratio, b = a + ratio, sum = 0;
		for (int j = (int)a; j < b && j < from; j++) sum += p[j * step] * ((b < j + 1 ? b : j + 1) - (a > j ? a : j));
		p[i * step] = (uint8_t)(sum / ratio + 0.5f);
	}
}

// Only a picture too large for the signal is made smaller.
static uint8_t *fit(uint8_t *p, int *w, int *h)
{
	int pitch = *w * 3;
	if (*h > PICTURE_H) {
		for (int x = 0; x < pitch; x++) shrink(p + x, *h, PICTURE_H, pitch);
		*h = PICTURE_H;
	}
	if (*w > PICTURE_W) {
		for (int y = 0; y < *h; y++) {
			for (int c = 0; c < 3; c++) shrink(p + y * pitch + c, *w, PICTURE_W, 3);
			memmove(p + y * PICTURE_W * 3, p + y * pitch, PICTURE_W * 3);
		}
		*w = PICTURE_W;
	}
	return p;
}

// The picture as it is shown, turned and w x h.
static uint8_t *load(const Shot *s, int turn, int *w, int *h)
{
	char full[1024];
	int n;
	snprintf(full, sizeof full, "%s/%s", shots_dir, s->path);
	uint8_t *p = stbi_load(full, w, h, &n, 3);
	if (p && (*w != s->w || *h != s->h)) { stbi_image_free(p); return 0; }
	if (!p) return 0;
	if (!turn) return fit(p, w, h);
	int sw = *w, sh = *h;
	uint8_t *out = malloc((size_t)(sw * sh * 3)), *q = out;
	if (turn & 1) { *w = sh; *h = sw; }
	for (int y = 0; out && y < *h; y++) for (int x = 0; x < *w; x++, q += 3) {
		int i = turn == 1 ? (sh - 1 - x) * sw + y : turn == 2 ? (sh - 1 - y) * sw + sw - 1 - x : x * sw + sw - 1 - y;
		memcpy(q, p + i * 3, 3);
	}
	stbi_image_free(p);
	return out ? fit(out, w, h) : 0;
}

// Their dots are square.
static int handheld(const char *core)
{
	static const char *const names[] = { "GBA", "GAMEBOY", "Gameboy", "GBC", "SGB", "WonderSwan", "AtariLynx", "NGP", "PokemonMini" };
	for (size_t i = 0; i < sizeof names / sizeof *names; i++) if (!strncmp(core, names[i], strlen(names[i]))) return 1;
	return 0;
}

// Width | height << 8 of the picture on the screen, 0 for 4:3.
static int shape(const Shot *s, int turn)
{
	int x = 4, y = 3;
	if (handheld(s->core) && s->w < 256 && s->h < 256) { x = s->w; y = s->h; }
	else if (!(turn & 1)) return 0;
	return turn & 1 ? y | x << 8 : x | y << 8;
}

static uint8_t *make_thumb(const Shot *s, int turn, int *dark)
{
	int w, h;
	uint8_t *p = load(s, turn, &w, &h);
	if (!p) return 0;
	uint8_t *out = calloc(THUMB_W * THUMB_H, 3);
	// a dot of the interface is half as wide as it is tall
	int tw = THUMB_W, th = THUMB_H, form = shape(s, turn);
	if (form) {
		int x = form & 255, y = form >> 8;
		th = THUMB_W * y / x / 2;
		if (th > THUMB_H) { th = THUMB_H; tw = THUMB_H * 2 * x / y; }
	}
	int left = (THUMB_W - tw) / 2, top = (THUMB_H - th) / 2;
	long light = 0;
	for (int y = 0; out && y < th; y++) for (int x = 0; x < tw; x++) {
		int x0 = x * w / tw, x1 = (x + 1) * w / tw, y0 = y * h / th, y1 = (y + 1) * h / th, sum[3] = { 0 }, count = 0;
		if (x1 <= x0) x1 = x0 + 1;
		if (y1 <= y0) y1 = y0 + 1;
		for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++, count++)
			for (int c = 0; c < 3; c++) sum[c] += p[(j * w + i) * 3 + c];
		uint8_t *q = out + ((top + y) * THUMB_W + left + x) * 3;
		for (int c = 0; c < 3; c++) q[2 - c] = (uint8_t)(sum[c] / count);
		light += (sum[0] + sum[1] * 2 + sum[2]) / count / 4;
	}
	stbi_image_free(p);
	*dark = light / (tw * th) < 10;
	return out;
}

static void *thumb_worker(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&lock);
	for (;;) {
		int i = -1;
		for (int k = 0; k < wanted_count && i < 0; k++) if (!shots[wanted[k]].tried) i = wanted[k];
		if (i < 0) { pthread_cond_wait(&work, &lock); continue; }
		int dark = 0, turn = shots[i].turn;
		pthread_mutex_unlock(&lock);
		uint8_t *t = make_thumb(&shots[i], turn, &dark);
		pthread_mutex_lock(&lock);
		if (shots[i].turn != turn) { free(t); continue; } // turned meanwhile
		if (thumbs_kept >= THUMBS_KEPT) { // the one unused for longest goes
			int old = -1;
			for (int k = 0; k < shot_count; k++) if (shots[k].thumb && (old < 0 || shots[k].used < shots[old].used)) old = k;
			free(shots[old].thumb);
			shots[old].thumb = 0;
			shots[old].tried = 0;
			thumbs_kept--;
		}
		shots[i].tried = 1;
		shots[i].dark = dark;
		shots[i].thumb = t;
		shots[i].used = tick;
		if (t) thumbs_kept++;
		thumbs_new = 1;
	}
	return 0;
}

static void want(int i) // with the lock held
{
	shots[i].used = tick;
	if (!shots[i].tried && wanted_count < (int)(sizeof wanted / sizeof *wanted)) wanted[wanted_count++] = i;
}

// The newest picture of a group that is not almost black.
static int cover(const Group *g)
{
	for (int i = 0; i < g->count && i < 6; i++) {
		int s = g->shot[i];
		if (!shots[s].tried) { want(s); return i ? g->shot[0] : s; }
		if (shots[s].thumb && !shots[s].dark) { shots[s].used = tick; return s; }
	}
	shots[g->shot[0]].used = tick;
	return g->shot[0];
}

// ----------------------------------------------------------------- drawing

static int W, H, SX, SY; // the picture in back; a drawing dot is SX x SY of its dots
static int LW, LH;       // its size in drawing dots

static void surface(int w, int h)
{
	W = w; H = h;
	SX = w >= 960 ? 4 : w >= 480 ? 2 : 1;
	SY = h >= 400 ? 2 : 1;
	LW = w / SX; LH = h / SY;
}

static void box(int x, int y, int w, int h, int color)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > LW) w = LW - x;
	if (y + h > LH) h = LH - y;
	for (int j = 0; j < h * SY; j++) {
		uint8_t *p = back + ((y * SY + j) * W + x * SX) * 3;
		for (int i = 0; i < w * SX; i++, p += 3) { p[0] = (uint8_t)color; p[1] = (uint8_t)(color >> 8); p[2] = (uint8_t)(color >> 16); }
	}
}

static void frame(int x, int y, int w, int h, int t, int color)
{
	box(x, y, w, t, color); box(x, y + h - t, w, t, color); box(x, y, t, h, color); box(x + w - t, y, t, h, color);
}

enum { SMALL = 5, LARGE = 6 }; // font widths

static int text(int x, int y, const char *s, int color, int font)
{
	int rows = font == LARGE ? 12 : 8;
	for (; *s; s++, x += font) {
		int c = (unsigned char)*s;
		if (c < 32 || c > 126) { if ((c & 0xC0) == 0x80) { x -= font; continue; } c = '?'; } // one mark per UTF-8 letter
		const uint8_t *g = font == LARGE ? font_6x12[c - 32] : font_5x8[c - 32];
		for (int j = 0; j < rows; j++) for (int i = 0; i < font; i++) if (g[j] >> (7 - i) & 1) box(x + i, y + j, 1, 1, color);
	}
	return x;
}

static void text_right(int x, int y, const char *s, int color, int font) { text(x - (int)strlen(s) * font, y, s, color, font); }

static void text_fit(int x, int y, const char *s, int width, int color, int font)
{
	char t[128];
	int most = width / font;
	if (most > (int)sizeof t - 1) most = sizeof t - 1;
	if ((int)strlen(s) > most) snprintf(t, sizeof t, "%.*s..", most > 2 ? most - 2 : 0, s);
	else snprintf(t, sizeof t, "%s", s);
	text(x, y, t, color, font);
}

static int key(int x, int y, const char *s)
{
	int w = (int)strlen(s) * SMALL + 5;
	box(x, y, w, 10, DIM);
	text(x + 3, y + 1, s, FG, SMALL);
	return x + w + 4;
}

static int hint(int x, int y, const char *k, const char *what) { return text(key(x, y, k), y + 1, what, FG, SMALL) + 8; }

enum { GRID_HINTS = 106 };
static void grid_hints(int right, int y) { hint(hint(right - GRID_HINTS, y, "Y", "search"), y, "Start", "menu"); }

static void draw_thumb(int x, int y, int shot, int count)
{
	const uint8_t *t = shots[shot].thumb;
	if (t) for (int j = 0; j < THUMB_H; j++) memcpy(back + ((y + j) * W + x * 2) * 3, t + j * THUMB_W * 3, THUMB_W * 3);
	else box(x, y, THUMB_W / 2, THUMB_H, 0x1E1E24);
	if (count) {
		char n[12];
		snprintf(n, sizeof n, "%d", count);
		int w = (int)strlen(n) * SMALL + 5;
		box(x + THUMB_W / 2 - w, y + THUMB_H - 10, w, 10, BG);
		text(x + THUMB_W / 2 - w + 3, y + THUMB_H - 9, n, FG, SMALL);
	}
}

// ----------------------------------------------------------- user settings

typedef struct { char *name; int value; } Choice;
typedef struct { Choice *at; int count; } Choices;
static Choices timings; // of a path or of "core WxH"
static Choices turns;   // of a path, a core or "core/title"
static const char *const turn_names[4] = { "Turn 0", "Turn 90", "Turn 180", "Turn 270" };

static int choice(const Choices *c, const char *name) { for (int i = 0; i < c->count; i++) if (!strcmp(c->at[i].name, name)) return c->at[i].value; return -1; }

static void choose(Choices *c, const char *name, int value)
{
	int i = 0;
	while (i < c->count && strcmp(c->at[i].name, name)) i++;
	if (i == c->count) {
		c->at = grow(c->at, c->count, sizeof *c->at);
		c->at[c->count++].name = strdup(name);
	}
	c->at[i].value = value;
}

static void load_choices(void)
{
	char line[1200];
	FILE *f = fopen(settings_path, "r");
	if (!f) return;
	while (fgets(line, sizeof line, f)) {
		char *tab = strchr(line, '\t');
		line[strcspn(line, "\r\n")] = 0;
		if (!tab) continue;
		*tab++ = 0;
		for (int p = 0; p < PROFILES; p++) if (!strcmp(line, profile_names[p])) choose(&timings, tab, p);
		for (int t = 0; t < 4; t++) if (!strcmp(line, turn_names[t])) choose(&turns, tab, t);
	}
	fclose(f);
}

static void save_choices(void)
{
	char temporary[256];
	snprintf(temporary, sizeof temporary, "%s.new", settings_path);
	FILE *f = fopen(temporary, "w");
	if (!f) { perror(temporary); return; }
	int ok = 1;
	for (int i = 0; i < timings.count; i++) ok &= fprintf(f, "%s\t%s\n", profile_names[timings.at[i].value], timings.at[i].name) > 0;
	for (int i = 0; i < turns.count; i++) if (turns.at[i].value) ok &= fprintf(f, "%s\t%s\n", turn_names[turns.at[i].value], turns.at[i].name) > 0;
	if (fclose(f) || !ok || rename(temporary, settings_path)) perror(settings_path);
}

static const char *size_name(const Shot *s)
{
	static char name[300];
	snprintf(name, sizeof name, "%s %dx%d", s->core, s->turn & 1 ? s->h : s->w, s->turn & 1 ? s->w : s->h);
	return name;
}

// The size on the screen.
static int wide(const Shot *s) { int w = s->turn & 1 ? s->h : s->w; return w < PICTURE_W ? w : PICTURE_W; }
static int high(const Shot *s) { int h = s->turn & 1 ? s->w : s->h; return h < PICTURE_H ? h : PICTURE_H; }

static int saved_profile(const Shot *s)
{
	int p = choice(&timings, s->path);
	if (p < 0) p = choice(&timings, size_name(s));
	return p < 0 ? P_AUTO : p;
}

// The raster of one entry of the timing list; FROM_NOWHERE when it cannot be.
static int entry_mode(const Shot *s, int profile, Mode *m)
{
	int w = wide(s), h = high(s), pal = !handheld(s->core) && pal_game(s->core, s->title, h);
	if (s->turn & 1) {
		if (profile != P_AUTO) return turned_mode(profile, w, h, m) ? FROM_USER : FROM_NOWHERE;
		return turned_mode(P_60, w, h, m) || turned_mode(P_50, w, h, m) ? FROM_ESTIMATE : FROM_NOWHERE;
	}
	if (profile == P_AUTO) return auto_mode(s->core, s->measured, w, h, pal, m);
	return profile_mode(profile, w, h, pal, m) ? FROM_USER : FROM_NOWHERE;
}

static int shot_mode(const Shot *s, int profile, Mode *m)
{
	int from = entry_mode(s, profile, m);
	return from ? from : entry_mode(s, P_AUTO, m);
}

// The entries the list shows: the consoles only when the machine is unknown,
// or when one of them was saved.
static int offered(const Shot *s, int profile, Mode *m)
{
	if (profile != P_AUTO && profile != P_60 && profile != P_50 && profile != saved_profile(s) &&
		(handheld(s->core) || core_profile(s->core) != P_AUTO)) return FROM_NOWHERE;
	return entry_mode(s, profile, m);
}

// What a turn is saved for: the game, or the core (an arcade game is one)
// when the file does not name it.
static const char *game_name(const Shot *s)
{
	static char name[600];
	if (!strcmp(s->core, "No core")) return s->path;
	snprintf(name, sizeof name, "%s%s%s", s->core, *s->title ? "/" : "", s->title);
	return name;
}

static void turn_game(const Shot *s)
{
	int turn = (s->turn + 1) & 3;
	char *game = strdup(game_name(s));
	pthread_mutex_lock(&lock);
	for (int i = 0; i < shot_count; i++) {
		if (strcmp(game_name(&shots[i]), game)) continue;
		shots[i].turn = turn;
		shots[i].tried = 0;
		if (shots[i].thumb) { free(shots[i].thumb); shots[i].thumb = 0; thumbs_kept--; }
	}
	pthread_mutex_unlock(&lock);
	choose(&turns, game, turn);
	free(game);
	save_choices();
}

static const char *const origin[] = { "not available", "measured", "from table", "estimated", "chosen" };

// ----------------------------------------------------------------- screens

enum { GAMES, SHOTS, VIEW, MENU, CORES, SEARCH } screen = GAMES;
static int under_menu; // the screen Menu was opened from

static char **tabs;    // core names, newest first; tab 0 is every core
static int tab_count, tab;
static int *list, list_count;      // groups shown
static int at_group, at_shot;      // positions in list and in open_group
static Group open_group;           // the shots shown, with Recent as a group of its own
static int by_name, menu_at, core_at, osk_at;
static char query[40];

static uint8_t *view_pixels;       // the full screen picture, BGR
static int view_shot = -1, view_profile, view_from, panel, panel_at, panel_scope;
static double info_until;
static int info_drawn;
static Mode shown;                 // the raster on the screen
static int shown_shape;
static int dirty = 1;

static const char osk[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_ ";
enum { OSK_COLS = 13, OSK_KEYS = sizeof osk - 1 };

static int matches(const Shot *s)
{
	char words[sizeof query];
	snprintf(words, sizeof words, "%s", query);
	for (char *save, *w = strtok_r(words, " ", &save); w; w = strtok_r(0, " ", &save))
		if (!strcasestr(s->title, w) && !strcasestr(s->core, w) && !strcasestr(s->path, w)) return 0;
	return 1;
}

static int group_by_name(const void *a, const void *b)
{
	const Group *x = &groups[*(const int *)a], *y = &groups[*(const int *)b];
	if (x->dated != y->dated) return x->dated - y->dated;
	int c = x->dated ? strcmp(y->title, x->title) : strcasecmp(x->title, y->title);
	return c ? c : strcmp(x->core, y->core);
}

static void refill(void)
{
	list_count = 0;
	for (int g = 0; g < group_count; g++) {
		if (tab && strcmp(groups[g].core, tabs[tab])) continue;
		int found = !*query;
		for (int i = 0; !found && i < groups[g].count; i++) found = matches(&shots[groups[g].shot[i]]);
		if (found) list[list_count++] = g;
	}
	if (by_name) qsort(list, (size_t)list_count, sizeof *list, group_by_name);
	at_group = 0;
	dirty = 1;
}

static void open_shots(const Group *g, int only_matches)
{
	open_group.core = g->core;
	open_group.title = g->title;
	open_group.dated = g->dated;
	open_group.count = 0;
	for (int i = 0; i < g->count; i++) if (!only_matches || !*query || matches(&shots[g->shot[i]])) open_group.shot[open_group.count++] = g->shot[i];
	at_shot = 0;
	screen = SHOTS;
	dirty = 1;
}

static void open_recent(void)
{
	open_group.core = "";
	open_group.title = "Recent screenshots";
	open_group.dated = 0;
	open_group.count = shot_count;
	for (int i = 0; i < shot_count; i++) open_group.shot[i] = i;
	at_shot = 0;
	screen = SHOTS;
	dirty = 1;
}

static void heading(const char *title, int at, int count, int hints)
{
	char n[32];
	snprintf(n, sizeof n, "%d / %d", count ? at + 1 : 0, count);
	int right = 304 - ((int)strlen(n) + 2) * LARGE;
	if (hints) { grid_hints(right, 10); right -= GRID_HINTS + LARGE; }
	text_fit(16, 9, title, right - 16, FG, LARGE);
	text_right(304, 9, n, MUTED, LARGE);
}

static void draw_tabs(void)
{
	key(16, 25, "L");
	key(294, 25, "R");
	// as many as fit, the current one always among them
	int first = 0, x;
	for (;; first++) {
		x = 34;
		for (int t = first; t <= tab; t++) x += (int)strlen(tabs[t]) * SMALL + 10;
		if (x - 10 <= 290 || first == tab) break;
	}
	x = 34;
	for (int t = first; t < tab_count; t++) {
		int w = (int)strlen(tabs[t]) * SMALL;
		if (x + w > 290) break;
		if (t == tab) box(x - 3, 24, w + 6, 12, ACCENT);
		text(x, 26, tabs[t], t == tab ? BG : MUTED, SMALL);
		x += w + 10;
	}
}

static void draw_grid(int games, int count, int at)
{
	int first = at / PAGE * PAGE;
	pthread_mutex_lock(&lock);
	tick++;
	wanted_count = 0;
	for (int i = 0; i < PAGE && first + i < count; i++) {
		int x = 16 + i % COLS * 74, y = 42 + i / COLS * 56;
		if (first + i == at) frame(x - 4, y - 4, 74, 58, 3, ACCENT);
		if (games) {
			const Group *g = &groups[list[first + i]];
			draw_thumb(x, y, cover(g), g->count);
		} else {
			int s = open_group.shot[first + i];
			want(s);
			draw_thumb(x, y, s, 0);
		}
	}
	for (int i = first + PAGE; i < first + 2 * PAGE && i < count; i++) // the next page
		want(games ? groups[list[i]].shot[0] : open_group.shot[i]);
	pthread_cond_signal(&work);
	pthread_mutex_unlock(&lock);
}

static void draw_left_out(int y)
{
	char line[80];
	if (!left_out) return;
	text(16, y, "Screenshots left out", FG, SMALL);
	snprintf(line, sizeof line, "%d scaled: taken without Left Shift", left_out);
	text(16, y += 12, line, MUTED, SMALL);
	text(16, y + 12, "Their names are in /tmp/mistershots.log", MUTED, SMALL);
}

static void draw_games(void)
{
	char line[200];
	if (*query) snprintf(line, sizeof line, "Search: %s", query);
	heading(*query ? line : "MiSTerShots", at_group, list_count, 1);
	draw_tabs();
	draw_grid(1, list_count, at_group);
	if (!list_count) {
		text(16, 60, shot_count ? "Nothing found" : "No raw screenshots on the SD card", FG, LARGE);
		if (!shot_count) text(16, 78, "Take them with Left Shift + Win + Print Screen", MUTED, SMALL);
		if (!shot_count) draw_left_out(100);
		return;
	}
	const Group *g = &groups[list[at_group]];
	text_fit(16, 207, group_name(g), 288, FG, LARGE);
	snprintf(line, sizeof line, "%s  %d shot%s  last screenshot %s", g->core, g->count, g->count == 1 ? "" : "s", nice_date(shots[g->shot[0]].date));
	text_fit(16, 220, line, 288, MUTED, SMALL);
}

static void draw_shots(void)
{
	char line[200];
	heading(group_name(&open_group), at_shot, open_group.count, 0);
	snprintf(line, sizeof line, "%s%s%d shot%s", open_group.core, *open_group.core ? "  " : "", open_group.count, open_group.count == 1 ? "" : "s");
	text(16, 26, line, MUTED, SMALL);
	grid_hints(304, 25);
	draw_grid(0, open_group.count, at_shot);
	const Shot *s = &shots[open_group.shot[at_shot]];
	Mode m;
	int from = shot_mode(s, saved_profile(s), &m);
	snprintf(line, sizeof line, "%s%s%s", *s->title ? s->title : s->core, digits(s->order, 8) ? "  " : "", nice_date(s->date));
	text_fit(16, 207, line, 288, FG, LARGE);
	if (from) snprintf(line, sizeof line, "%s  %.2f Hz", size_name(s), mode_refresh(&m));
	else snprintf(line, sizeof line, "%s", size_name(s));
	text(16, 220, line, MUTED, SMALL);
	snprintf(line, sizeof line, "timing: %s", origin[from]);
	text_right(304, 220, line, ACCENT, SMALL);
}

static const char *const menu_items[] = { "Search", "Recent screenshots", "Choose core", "Sort", "Close" };
enum { MENU_ITEMS = 5 };

static void draw_list(const char *title, const char *const *items, int count, int at)
{
	int rows = 12, first = at < rows ? 0 : at - rows + 1;
	text(16, 9, title, FG, LARGE);
	for (int i = first; i < count && i < first + rows; i++) {
		int y = 30 + (i - first) * 15;
		if (i == at) box(12, y - 3, 296, 14, ACCENT);
		text_fit(16, y, items[i], 200, i == at ? BG : FG, SMALL);
		if (screen == MENU && i == 3) text_right(304, y, by_name ? "by name" : "newest first", i == at ? BG : MUTED, SMALL);
	}
	if (screen == MENU) {
		text_right(304, 11, "version " VERSION, MUTED, SMALL);
		draw_left_out(130);
	}
	hint(hint(16, 217, "A", "open"), 217, "B", "back");
}

static void draw_search(void)
{
	char line[80];
	text(16, 9, "Search", FG, LARGE);
	snprintf(line, sizeof line, "%d found", list_count);
	text_right(304, 9, line, MUTED, LARGE);
	box(16, 26, 288, 16, 0x26262E);
	snprintf(line, sizeof line, "%s_", query);
	text(20, 28, line, ACCENT, LARGE);
	for (int i = 0; i < OSK_KEYS; i++) {
		int x = 16 + i % OSK_COLS * 22, y = 50 + i / OSK_COLS * 18;
		char c[2] = { osk[i], 0 };
		if (i == osk_at) box(x, y, 20, 16, ACCENT);
		else box(x, y, 20, 16, 0x26262E);
		if (osk[i] == ' ') text(x + 3, y + 4, "spc", i == osk_at ? BG : FG, SMALL);
		else text(x + 7, y + 2, c, i == osk_at ? BG : FG, LARGE);
	}
	pthread_mutex_lock(&lock);
	tick++;
	wanted_count = 0;
	for (int i = 0; i < COLS && i < list_count; i++) draw_thumb(16 + i * 74, 112, cover(&groups[list[i]]), groups[list[i]].count);
	pthread_cond_signal(&work);
	pthread_mutex_unlock(&lock);
	for (int i = 0; i < COLS && i < list_count; i++) text_fit(16 + i * 74, 165, group_name(&groups[list[i]]), 66, MUTED, SMALL);
	text(16, 190, "Game, core or file name. A keyboard works too.", MUTED, SMALL);
	int x = hint(16, 210, "A", "type");
	x = hint(x, 210, "Y", "delete");
	x = hint(x, 210, "Start", "show results");
	hint(x, 210, "B", "clear");
}

static void draw_view(const Mode *mode)
{
	const Shot *s = &shots[view_shot];
	char line[200];
	memcpy(back, view_pixels, (size_t)(W * H * 3));
	info_drawn = 0;
	int margin = LW / 20;
	if (panel) {
		int w = 144, x = LW - w, y = LH > 200 ? 14 : 4, step = LH > 200 ? 14 : 11;
		box(x, 0, w, LH, BG);
		x += 6;
		text(x, y, "Timing", FG, LARGE);
		y += step + 4;
		for (int p = 0; p < PROFILES; p++) {
			Mode m;
			int from = offered(s, p, &m), color = p == panel_at ? BG : FG;
			if (!from) continue;
			if (p == panel_at) box(x - 3, y - 2, w - 4 - margin, step - 1, ACCENT);
			snprintf(line, sizeof line, "%s%s%s", profile_names[p], p ? "" : ": ", p ? "" : from == FROM_TABLE ? profile_names[core_profile(s->core)] : origin[from]);
			text(x, y, line, color, SMALL);
			snprintf(line, sizeof line, "%.2f", mode_refresh(&m));
			text_right(LW - margin - 2, y, line, color, SMALL);
			y += step;
		}
		y += 3;
		text(x, y, "Save it for", MUTED, SMALL);
		if (panel_scope == 2) snprintf(line, sizeof line, "< All %s >", size_name(s));
		else snprintf(line, sizeof line, "< %s >", panel_scope ? "This screenshot" : "Don't save");
		text_fit(x, y + 10, line, LW - margin - x, ACCENT, SMALL);
		if (y + 34 < LH) hint(hint(x, y + 24, "A", panel_scope ? "save" : "OK"), y + 24, "B", "cancel");
		if (y + 58 < LH) { text(x, y + 40, "For the CRT. On HDMI", MUTED, SMALL); text(x, y + 49, "leave it on Auto.", MUTED, SMALL); }
		return;
	}
	if (now_ms() >= info_until) return;
	info_drawn = 1;
	int narrow = LW < 224, top = LH - 48 - 12 * narrow;
	box(0, top, LW, LH - top, BG);
	snprintf(line, sizeof line, "%d / %d", at_shot + 1, open_group.count);
	text_right(LW - margin, top + 4, line, MUTED, SMALL);
	text_fit(margin, top + 2, *s->title ? s->title : nice_date(s->date), LW - 2 * margin - ((int)strlen(line) + 1) * SMALL, FG, LARGE);
	snprintf(line, sizeof line, "%s %.2f Hz, %s%s", size_name(s), mode_refresh(mode), origin[view_from], s->w * s->h != W * H ? ", reduced" : "");
	text_fit(margin, top + 16, line, LW - 2 * margin, MUTED, SMALL);
	int x = hint(hint(margin, top + 28, "Y", "timing"), top + 28, "A", "rotate"), y = top + 28;
	if (narrow) { x = margin; y += 12; }
	hint(hint(x, y, "B", "back"), y, "Start", "hide");
}

static const Mode interface_mode = { 12563424, 640, 20, 60, 80, 240, 3, 3, 16, 0 };

static void render(void)
{
	Mode m = interface_mode;
	if (screen == VIEW) {
		const Shot *s = &shots[view_shot];
		surface(wide(s), high(s));
		int from = shot_mode(s, view_profile, &m);
		if (from) view_from = from;
		else m = shown;
		draw_view(&m);
	} else {
		surface(640, 240);
		box(0, 0, LW, LH, BG);
		if (screen == GAMES) draw_games();
		else if (screen == SHOTS) draw_shots();
		else if (screen == MENU) draw_list("MiSTerShots", menu_items, MENU_ITEMS, menu_at);
		else if (screen == CORES) draw_list("Choose core", (const char *const *)tabs, tab_count, core_at);
		else draw_search();
	}
	int form = screen == VIEW ? shape(&shots[view_shot], shots[view_shot].turn) : 0, change = !mode_same(&m, &shown) || form != shown_shape;
	if (core_show(W, H, change ? &m : 0, form)) { shown = m; shown_shape = form; dirty = 0; }
	else if (change && screen == VIEW) { // the core kept the raster it had
		fprintf(stderr, "refused: %s at %d Hz\n", shots[view_shot].path, m.hz);
		screen = SHOTS;
	}
}

// ------------------------------------------------------------------- input

static int open_view(int shot)
{
	const Shot *s = &shots[shot];
	Mode m;
	int w, h;
	if (!shot_mode(s, saved_profile(s), &m)) return 0;
	uint8_t *p = load(s, s->turn, &w, &h);
	if (!p) return 0;
	for (int i = 0; i < w * h; i++) { uint8_t t = p[i * 3]; p[i * 3] = p[i * 3 + 2]; p[i * 3 + 2] = t; }
	stbi_image_free(view_pixels);
	view_pixels = p;
	view_shot = shot;
	view_profile = saved_profile(s);
	panel = 0;
	screen = VIEW;
	dirty = 1;
	return 1;
}

static int move(int at, int count, int pad)
{
	if (!count) return 0;
	if (pad & B_LEFT) at--;
	if (pad & B_RIGHT) at++;
	if (pad & B_UP) at -= COLS;
	if (pad & B_DOWN) at = at / COLS == (count - 1) / COLS ? at + COLS : at + COLS < count ? at + COLS : count - 1;
	return at < 0 ? pad & B_UP ? at + COLS : 0 : at >= count ? pad & B_DOWN ? at - COLS : count - 1 : at;
}

static void change_tab(int to)
{
	tab = (to + tab_count) % tab_count;
	refill();
}

static void type_letter(int c)
{
	size_t n = strlen(query);
	if (c == '\b') { if (n) query[n - 1] = 0; }
	else if (n + 1 < sizeof query) { query[n] = (char)c; query[n + 1] = 0; }
	tab = 0;
	refill();
}

static int running = 1;

static void press_panel(int pad)
{
	const Shot *s = &shots[view_shot];
	if (pad & (B_UP | B_DOWN)) {
		Mode m;
		int p = panel_at;
		do p = (p + (pad & B_DOWN ? 1 : PROFILES - 1)) % PROFILES; while (p != P_AUTO && !offered(s, p, &m));
		panel_at = view_profile = p; // shown at once
	}
	if (pad & B_LEFT) panel_scope = (panel_scope + 2) % 3;
	if (pad & B_RIGHT) panel_scope = (panel_scope + 1) % 3;
	if (pad & B_OPEN) {
		if (panel_scope == 1 || (panel_scope == 2 && choice(&timings, s->path) >= 0)) choose(&timings, s->path, panel_at);
		if (panel_scope == 2) choose(&timings, size_name(s), panel_at);
		if (panel_scope) save_choices();
		panel = 0;
		info_until = now_ms() + 4000;
	}
	if (pad & (B_BACK | B_TIMING)) { panel = 0; view_profile = saved_profile(s); }
}

static void press(int pad)
{
	dirty = 1;
	switch (screen) {
	case GAMES:
		if (pad & B_ARROWS) at_group = move(at_group, list_count, pad);
		if (pad & B_PREV) change_tab(tab - 1);
		if (pad & B_NEXT) change_tab(tab + 1);
		if (pad & B_OPEN && list_count) open_shots(&groups[list[at_group]], 1);
		if (pad & B_BACK && *query) { *query = 0; refill(); }
		if (pad & B_MENU) { under_menu = screen; screen = MENU; menu_at = 0; }
		if (pad & B_TIMING) { screen = SEARCH; tab = 0; refill(); }
		break;
	case SHOTS:
		if (pad & B_ARROWS) at_shot = move(at_shot, open_group.count, pad);
		if (pad & B_PREV) at_shot = at_shot >= PAGE ? at_shot - PAGE : 0;
		if (pad & B_NEXT) at_shot = at_shot + PAGE < open_group.count ? at_shot + PAGE : open_group.count - 1;
		if (pad & B_BACK) screen = GAMES;
		if (pad & B_MENU) { under_menu = screen; screen = MENU; menu_at = 0; }
		if (pad & B_TIMING) { screen = SEARCH; tab = 0; refill(); }
		if (pad & B_OPEN && open_view(open_group.shot[at_shot])) info_until = now_ms() + 4000;
		break;
	case VIEW:
		if (panel) { press_panel(pad); break; }
		if (pad & (B_LEFT | B_PREV | B_RIGHT | B_NEXT)) {
			int to = at_shot + (pad & (B_LEFT | B_PREV) ? -1 : 1);
			if (to >= 0 && to < open_group.count && open_view(open_group.shot[to])) at_shot = to;
		}
		if (pad & B_MENU) info_until = now_ms() < info_until ? 0 : now_ms() + 1e9;
		if (pad & B_TIMING) { panel = 1; panel_at = view_profile; panel_scope = 2; }
		if (pad & B_OPEN) { turn_game(&shots[view_shot]); if (open_view(view_shot) && info_until < now_ms() + 4000) info_until = now_ms() + 4000; }
		if (pad & B_BACK) screen = SHOTS;
		break;
	case MENU:
		if (pad & B_UP) menu_at = (menu_at + MENU_ITEMS - 1) % MENU_ITEMS;
		if (pad & B_DOWN) menu_at = (menu_at + 1) % MENU_ITEMS;
		if (pad & (B_BACK | B_MENU)) screen = under_menu;
		if (pad & B_OPEN) switch (menu_at) {
		case 0: screen = SEARCH; tab = 0; refill(); break;
		case 1: if (shot_count) open_recent(); break;
		case 2: screen = CORES; core_at = tab; break;
		case 3: by_name = !by_name; refill(); break;
		case 4: running = 0; command("load_core /media/fat/menu.rbf\n"); break;
		}
		break;
	case CORES:
		if (pad & B_UP) core_at = (core_at + tab_count - 1) % tab_count;
		if (pad & B_DOWN) core_at = (core_at + 1) % tab_count;
		if (pad & B_BACK) screen = MENU;
		if (pad & B_OPEN) { *query = 0; screen = GAMES; change_tab(core_at); }
		break;
	case SEARCH:
		if (pad & B_LEFT) osk_at = osk_at % OSK_COLS ? osk_at - 1 : osk_at + OSK_COLS - 1;
		if (pad & B_RIGHT) osk_at = osk_at % OSK_COLS < OSK_COLS - 1 ? osk_at + 1 : osk_at - OSK_COLS + 1;
		if (pad & B_UP) osk_at = (osk_at + OSK_KEYS - OSK_COLS) % OSK_KEYS;
		if (pad & B_DOWN) osk_at = (osk_at + OSK_COLS) % OSK_KEYS;
		if (pad & B_OPEN) type_letter(osk[osk_at]);
		if (pad & B_TIMING) type_letter('\b');
		if (pad & B_MENU) screen = GAMES;
		if (pad & B_BACK) { if (!*query) screen = GAMES; *query = 0; refill(); }
		break;
	}
}

// PS/2 set 2
static void press_key(int code)
{
	static const struct { int code, pad; } moves[] = {
		{ 0x175, B_UP }, { 0x172, B_DOWN }, { 0x16B, B_LEFT }, { 0x174, B_RIGHT }, { 0x05A, B_OPEN }, { 0x15A, B_OPEN },
		{ 0x076, B_BACK }, { 0x17D, B_PREV }, { 0x17A, B_NEXT }, { 0x00D, B_MENU },
	};
	static const uint8_t letters[] = { 0x1C, 0x32, 0x21, 0x23, 0x24, 0x2B, 0x34, 0x33, 0x43, 0x3B, 0x42, 0x4B, 0x3A, 0x31, 0x44, 0x4D, 0x15,
		0x2D, 0x1B, 0x2C, 0x3C, 0x2A, 0x1D, 0x22, 0x35, 0x1A, 0x45, 0x16, 0x1E, 0x26, 0x25, 0x2E, 0x36, 0x3D, 0x3E, 0x46 };
	if (code == 0x05A && screen == SEARCH) { press(B_MENU); return; }
	if (code == 0x35 && screen == VIEW) { press(B_TIMING); return; } // Y
	for (size_t i = 0; i < sizeof moves / sizeof *moves; i++) if (moves[i].code == code) { press(moves[i].pad); return; }
	int c = 0;
	for (int i = 0; i < 36; i++) if (letters[i] == code) c = i < 26 ? 'a' + i : '0' + i - 26;
	if (code == 0x29) c = ' ';
	if (code == 0x4E) c = '-';
	if (code == 0x66) c = '\b';
	if (!c || screen == VIEW || screen == MENU || screen == CORES || (screen != SEARCH && (c == ' ' || c == '\b'))) return;
	screen = SEARCH;
	type_letter(c);
}

static uint16_t held;
static double repeat_at, held_since;
static int key_count = -1;

static void input(const Status *s)
{
	double t = now_ms();
	if (key_count >= 0 && s->key_count != key_count && !s->osd) press_key(s->key);
	key_count = s->key_count;
	uint16_t pad = s->osd ? 0 : s->pad, fresh = pad & (uint16_t)~held;
	if (fresh) { held_since = t; repeat_at = t + 350; press(fresh); }
	else if (pad & B_ARROWS && pad == held && t >= repeat_at) {
		repeat_at = t + (t - held_since > 1500 ? 45 : 110);
		press(pad & B_ARROWS);
	}
	held = pad;
}

// One pass of the program; 1 when it had something to draw.
static int step(void)
{
	Status s = core_status();
	input(&s);
	if (screen == VIEW && info_drawn && now_ms() >= info_until) dirty = 1;
	pthread_mutex_lock(&lock);
	if (thumbs_new) { thumbs_new = 0; if (screen == GAMES || screen == SHOTS || screen == SEARCH) dirty = 1; }
	pthread_mutex_unlock(&lock);
	if (!dirty) return 0;
	render();
	return 1;
}

static void start(void)
{
	scan("", "", 0);
	make_groups();
	load_choices();
	for (int i = 0; i < shot_count; i++) {
		int turn = choice(&turns, game_name(&shots[i]));
		if (turn > 0) shots[i].turn = turn;
	}
	list = malloc((size_t)(group_count + 1) * sizeof *list);
	open_group.shot = malloc((size_t)(shot_count + 1) * sizeof *open_group.shot);
	tabs = malloc((size_t)(group_count + 2) * sizeof *tabs);
	tabs[tab_count++] = "All";
	for (int pass = 0; pass < 2; pass++) // the shots without a core come last
		for (int g = 0; g < group_count; g++) {
			if ((strcmp(groups[g].core, "No core") == 0) != pass) continue;
			int t = 1;
			while (t < tab_count && strcmp(tabs[t], groups[g].core)) t++;
			if (t == tab_count) tabs[tab_count++] = groups[g].core;
		}
	refill();
	pthread_t worker;
	if (pthread_create(&worker, 0, thumb_worker, 0)) { perror("thread"); exit(1); }
}

#ifndef HOST
int main(int argc, char **argv)
{
	if (argc > 1) shots_dir = argv[1];
	double t = now_ms();
	start();
	printf("version " VERSION ", %d raw screenshots, %d groups, %.0f ms\n", shot_count, group_count, now_ms() - t);
	fflush(stdout);
	if (!core_start()) return 1;
	Status s = core_status();
	held = s.pad; // the button that started the program is not for it
	uint16_t frame_seen = s.frame;
	double seen = now_ms();
	while (running) {
		s = core_status();
		if (s.frame != frame_seen) { frame_seen = s.frame; seen = now_ms(); }
		else if (now_ms() - seen > 500) { // another core, or this one restarting
			if (!core_running() || now_ms() - seen > 10000) break;
			usleep(50000);
			continue;
		}
		if (!s.active && shown.hz) { // it was loaded again and shows nothing yet
			memset(&shown, 0, sizeof shown);
			dirty = 1;
		}
		if (!step()) usleep(5000);
	}
	return 0;
}
#else
// Commands: a button name, "type TEXT", "save FILE" (after the thumbnails), "wait MS".
int main(int argc, char **argv)
{
	if (argc > 1) shots_dir = argv[1];
	if (argc > 2) settings_path = argv[2];
	start();
	printf("%d raw screenshots, %d groups\n", shot_count, group_count);
	static const char *const names[] = { "right", "left", "down", "up", "open", "back", "timing", "menu", "prev", "next" };
	char line[300];
	held = 0;
	step();
	while (running && fgets(line, sizeof line, stdin)) {
		line[strcspn(line, "\n")] = 0;
		for (int i = 0; i < 10; i++) if (!strcmp(line, names[i])) { host_pad = (uint16_t)(1 << i); step(); host_pad = 0; step(); }
		if (!strncmp(line, "key ", 4)) { host_key = (int)strtol(line + 4, 0, 16); host_key_count = (host_key_count + 1) & 3; step(); }
		if (!strncmp(line, "wait ", 5)) usleep((useconds_t)atoi(line + 5) * 1000);
		if (!strncmp(line, "save ", 5)) {
			for (int idle = 0; idle < 40; ) { if (step()) idle = 0; else { idle++; usleep(5000); } }
			FILE *f = fopen(line + 5, "wb");
			fprintf(f, "P6\n%d %d\n255\n", host_w, host_h);
			for (int i = 0; i < host_w * host_h; i++) { fputc(host_picture[i * 3 + 2], f); fputc(host_picture[i * 3 + 1], f); fputc(host_picture[i * 3], f); }
			fclose(f);
			printf("%s: %dx%d %.2f kHz %.2f Hz shape %d:%d\n", line + 5, host_w, host_h, host_mode.hz / 1000.0 / mode_htotal(&host_mode), mode_refresh(&host_mode),
				host_shape ? host_shape & 255 : 4, host_shape ? host_shape >> 8 : 3);
		}
	}
	return 0;
}
#endif
