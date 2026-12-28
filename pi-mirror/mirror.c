/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * The stage mirror: the FM-1s' screens on a Raspberry Pi 5's HDMI output, one
 * box at a time, changing over at random moments. The only program on the card
 * (see README.md); the init script starts it, and again if it ever stops.
 *
 * Each FM-1 is a USB MIDI device running a build with CUdGEL's
 * firmware/fm1_mirror.h, which describes the messages. All of them are asked
 * for their screens all the time, so changing over is immediate. */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <sound/asound.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include "../ui/vs_gfx.h"

#define N 240                                     /* the FM-1's screen */
#define BAND (N * 8)
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

static int64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ll + t.tv_nsec / 1000000; }
static void say(const char *f, ...)
{
    va_list a; va_start(a, f);
    fprintf(stderr, "[%8.2f] ", (double)now_ms() / 1000); vfprintf(stderr, f, a); fputc('\n', stderr);
    va_end(a);
}

/* ---- settings ---- */
static const char *const COLOR[] = { "red", "bright", "white" };
static const char *const TV[] = { "4:3", "16:9" };
static const char *const OUTPUT[] = { "auto", "480p", "720p", "1080p" };
static const char *const SHOW[] = { "both", "cudgel", "iklwa" };
static const char *const ONOFF[] = { "off", "on" };
static struct { int color, size, right, down, tv, output, smin, smax, show, messages; } set = { 0, 88, 0, 0, 0, 0, 10, 40, 0, 1 };
static const struct { const char *name; int *v; const char *const *word; int lo, hi; const char *help; } SETTING[] = {
    { "switch_min", &set.smin, 0, 1, 3600, "Seconds each FM-1 stays on the TV: a random time between these two" },
    { "switch_max", &set.smax, 0, 1, 3600, 0 },
    { "show", &set.show, SHOW, 0, 2, "both, or only one of them: cudgel or iklwa" },
    { "color", &set.color, COLOR, 0, 2, "red (as on the FM-1), bright (a lighter red) or white. Old TVs blur red the most" },
    { "size", &set.size, 0, 50, 130, "Size of the picture, in percent of the TV's height. Old TVs hide the edges" },
    { "move_right", &set.right, 0, -50, 50, "Move the picture. Minus numbers go left and up" },
    { "move_down", &set.down, 0, -50, 50, 0 },
    { "tv", &set.tv, TV, 0, 1, "4:3 for an old TV, 16:9 for a wide one. If the picture looks squeezed or stretched, try the other" },
    { "output", &set.output, OUTPUT, 0, 3, "What goes out of HDMI: auto, 480p, 720p or 1080p. If the TV stays black, try 720p" },
    { "messages", &set.messages, ONOFF, 0, 1, "on or off: the words on the TV while no FM-1 is there" },
};
static void settings_read(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { say("no settings at %s, using the built-in ones", path); return; }
    char l[256];
    while (fgets(l, sizeof l, f)) {
        char name[32], val[32];
        l[strcspn(l, "#")] = 0;
        char *p = l; while (*p && !isalpha((unsigned char)*p)) ++p;      /* also skips a byte order mark */
        if (sscanf(p, "%31[a-zA-Z_] = %31s", name, val) != 2) continue;
        int ok = 0;
        for (int i = 0; i < COUNT(SETTING); ++i) {
            if (strcasecmp(name, SETTING[i].name)) continue;
            if (SETTING[i].word) { for (int k = 0; k <= SETTING[i].hi; ++k) if (!strcasecmp(val, SETTING[i].word[k])) { *SETTING[i].v = k; ok = 1; } }
            else { char *e; long v = strtol(val, &e, 10); if (e != val) { *SETTING[i].v = (int)(v < SETTING[i].lo ? SETTING[i].lo : v > SETTING[i].hi ? SETTING[i].hi : v); ok = 1; } }
        }
        say("setting %s = %s%s", name, val, ok ? "" : ": not understood, left as it was");
    }
    fclose(f);
}
static void settings_write(FILE *f)
{
    fprintf(f, "# FM-1 stage mirror. Change a value, save, and put the card back in the Pi.\r\n"
               "# A USB keyboard on the Pi changes these live; S on it saves them here.\r\n");
    for (int i = 0; i < COUNT(SETTING); ++i) {
        if (SETTING[i].help) fprintf(f, "\r\n# %s\r\n", SETTING[i].help);
        if (SETTING[i].word) fprintf(f, "%s = %s\r\n", SETTING[i].name, SETTING[i].word[*SETTING[i].v]);
        else fprintf(f, "%s = %d\r\n", SETTING[i].name, *SETTING[i].v);
    }
}

/* ---- the boxes ---- */
struct box {
    int used, fd, card, dev, kind, pictures, len, bad;     /* kind: 'C' or 'I', 0 until the first message */
    int64_t since, asked;
    uint8_t m[160], px[N * N];
};
static struct box boxes[8];
static int dirty = 1, frame;
static struct box *shown;                         /* the one on the TV */
static int64_t change_at;                         /* when to change over */

static void box_ask(struct box *b, uint8_t v)
{
    const uint8_t m[3] = { 0xb9, 109, v };        /* 2: a whole screen, 1: go on */
    if (write(b->fd, m, 3) < 0 && errno != EAGAIN) say("box %d: %s", b->card, strerror(errno));
    b->asked = now_ms();
}
static void box_drop(struct box *b)
{
    say("box %d (%c) is gone", b->card, b->kind ? b->kind : '?');
    close(b->fd);
    if (shown == b) shown = 0;
    b->used = 0; dirty = 1;
}
/* One whole message: F0 7D 'V' 'M' kind band lo hi token... F7 */
static void box_take(struct box *b)
{
    const uint8_t *m = b->m;
    if (b->len < 9 || m[1] != 0x7d || m[2] != 'V' || m[3] != 'M') return;
    if (m[5] >= N / 8) { b->bad = 1; return; }
    const unsigned at = m[5] * (unsigned)BAND;
    unsigned pos = at + m[6] + m[7] * 128u, ink = 1;
    for (int i = 8; i < b->len - 1; ++i) {
        const unsigned t = m[i];
        unsigned run = 6;
        if (t > 0x78) { ink = t - 0x78; continue; }
        if (t & 0x40) { const unsigned k = t & 31; run = k < 20 ? k + 1 : (k - 18) * 20; }
        for (unsigned j = 0; j < run; ++j, ++pos) {
            if (pos >= at + BAND) { b->bad = 1; return; }
            const unsigned d = t & 0x40 ? (t & 0x20 ? ink : 0) : (t >> (5 - j) & 1 ? ink : 0);
            b->px[pos] = (uint8_t)(d ^ (pos >= at + N ? b->px[pos - N] : 0)) & 7;
        }
    }
    if (b->kind != m[4]) { say("box %d is %s", b->card, m[4] == 'C' ? "CUdGEL" : m[4] == 'I' ? "IKLwA" : "unknown"); b->kind = m[4]; }
    if (!b->pictures++) dirty = 1;
    if (b == shown) dirty = 1;
}
static void box_read(struct box *b)
{
    uint8_t buf[4096];
    for (int turns = 0; turns < 16; ++turns) {
        const ssize_t n = read(b->fd, buf, sizeof buf);
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) break;
        if (n <= 0) { box_drop(b); return; }
        for (ssize_t i = 0; i < n; ++i) {
            const uint8_t c = buf[i];
            if (c >= 0xf8) continue;                                      /* clock and the like, anywhere */
            if (c == 0xf0) { if (b->len) b->bad = 1; b->m[0] = c; b->len = 1; }
            else if (!b->len) continue;
            else if (c == 0xf7) { b->m[b->len++] = c; box_take(b); b->len = 0; }
            else if (c & 0x80 || b->len >= COUNT(b->m) - 1) { b->bad = 1; b->len = 0; }
            else b->m[b->len++] = c;
        }
    }
    struct snd_rawmidi_status s = { .stream = SNDRV_RAWMIDI_STREAM_INPUT };
    if (!ioctl(b->fd, SNDRV_RAWMIDI_IOCTL_STATUS, &s) && s.xruns) { say("box %d: %zu bytes lost", b->card, s.xruns); b->bad = 1; }
}
static void boxes_scan(void)
{
    DIR *d = opendir("/dev/snd");
    for (struct dirent *e; d && (e = readdir(d));) {
        int card, dev, have = 0;
        if (sscanf(e->d_name, "midiC%dD%d", &card, &dev) != 2) continue;
        struct box *room = 0;
        for (int i = 0; i < COUNT(boxes); ++i) {
            if (boxes[i].used && boxes[i].card == card && boxes[i].dev == dev) have = 1;
            if (!boxes[i].used && !room) room = &boxes[i];
        }
        if (have || !room) continue;
        char path[300]; snprintf(path, sizeof path, "/dev/snd/%s", e->d_name);
        const int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        struct snd_rawmidi_params p = { .stream = SNDRV_RAWMIDI_STREAM_INPUT, .buffer_size = 1 << 18, .avail_min = 1 };
        if (ioctl(fd, SNDRV_RAWMIDI_IOCTL_PARAMS, &p)) say("box %d: small buffer (%s)", card, strerror(errno));
        memset(room, 0, sizeof *room);
        room->used = 1; room->fd = fd; room->card = card; room->dev = dev; room->since = now_ms();
        struct snd_rawmidi_info in = { .device = (unsigned)dev };
        say("box %d: MIDI device \"%s\"", card, ioctl(fd, SNDRV_RAWMIDI_IOCTL_INFO, &in) ? "?" : (char *)in.name);
        box_ask(room, 2); dirty = 1;
    }
    if (d) closedir(d);
}
static int wanted(const struct box *b) { return b->used && b->pictures && (!set.show || b->kind == (set.show == 1 ? 'C' : 'I')); }
static unsigned roll(unsigned n) { uint32_t r = 0; if (getrandom(&r, sizeof r, GRND_NONBLOCK) != sizeof r) r = (uint32_t)rand(); return r % n; }
static void change_later(void)
{
    const int lo = set.smin * 1000, hi = set.smax * 1000;
    change_at = now_ms() + lo + (hi > lo ? (int)roll((unsigned)(hi - lo)) : 0);
}
static void change(int asked_for)                 /* the next box, if there is one */
{
    const int from = shown ? (int)(shown - boxes) : COUNT(boxes) - 1;
    struct box *next = 0;
    if (asked_for && set.show) {                  /* held on one: hold the other instead */
        set.show = 3 - set.show;
        int any = 0; for (int i = 0; i < COUNT(boxes); ++i) any |= wanted(&boxes[i]);
        if (!any) set.show = 3 - set.show;
    }
    for (int i = 1; i <= COUNT(boxes) && !next; ++i) if (wanted(&boxes[(from + i) % COUNT(boxes)])) next = &boxes[(from + i) % COUNT(boxes)];
    if (next && next != shown) {
        if (shown) { shown->asked = 0; shown->bad = 1; }     /* out of sight: a fresh whole screen, in case a byte was lost */
        shown = next; dirty = 1;
        say("showing %s (box %d)", next->kind == 'C' ? "CUdGEL" : next->kind == 'I' ? "IKLwA" : "?", next->card);
    } else if (!next && shown) { shown = 0; dirty = 1; }
    change_later();
}

/* ---- the picture ---- */
static const uint32_t PAL[3][8] = {
    { 0, 0xd60006, 0xffb096, 0xffffff, 0x286eff, 0xd60006, 0xd60006, 0xd60006 },
    { 0, 0xff3c28, 0xffbea5, 0xffffff, 0x5a96ff, 0xff3c28, 0xff3c28, 0xff3c28 },
    { 0, 0xfff0e4, 0xfff0e4, 0xffffff, 0x96beff, 0xfff0e4, 0xfff0e4, 0xfff0e4 },
};
static uint32_t mix(uint32_t a, uint32_t b, uint32_t w)     /* w of 256 parts are b */
{
    return (((a & 0xff00ff) * (256 - w) + (b & 0xff00ff) * w) >> 8 & 0xff00ff) | (((a & 0xff00) * (256 - w) + (b & 0xff00) * w) >> 8 & 0xff00);
}
/* An output pixel covers one screen pixel, or parts of two: which, and how much of the second */
static void steps(int out, uint8_t *src, uint16_t *part)
{
    for (int i = 0; i < out; ++i) {
        const int a = i * N / out, over = (i + 1) * N - (a + 1) * out;
        src[i] = (uint8_t)a; part[i] = (uint16_t)(over > 0 && a < N - 1 ? over * 256 / N : 0);
    }
}
static void message(uint8_t *px)
{
    int found = 0;
    const int64_t t = now_ms();
    for (int i = 0; i < COUNT(boxes); ++i) if (boxes[i].used && !boxes[i].pictures && t - boxes[i].since > 5000) found = 1;
    vs_gfx_clear(C_BG);
    if (found) {
        vs_gfx_text_center(120, 76, "FM-1 FOUND", C_INK, 3);
        vs_gfx_text_center(120, 122, "BUT IT SENDS", C_INK, 2);
        vs_gfx_text_center(120, 144, "NO PICTURE", C_INK, 2);
    } else {
        vs_gfx_text_center(120, 88, "WAITING FOR", C_INK, 3);
        vs_gfx_text_center(120, 122, "THE FM-1", C_INK, 3);
    }
    for (int i = 0; i < N * N; ++i) px[i] = vs_fb[i / 8] >> (i & 7) & 1;
}
static void picture(uint32_t *out, int w, int h, int pitch)       /* pitch in pixels */
{
    static uint8_t words[N * N], sx[8192], sy[8192];
    static uint16_t px[8192], py[8192];
    const uint8_t *from = shown ? shown->px : words;
    memset(out, 0, (size_t)pitch * (size_t)h * 4);
    if (!shown) { if (!set.messages) return; message(words); }
    int ph = h * set.size / 100;
    const int whole = (ph + N / 2) / N * N;
    if (whole && abs(ph - whole) * 25 <= N) ph = whole;           /* nearly a whole step: exactly one, and sharp */
    if (ph < N) ph = N;
    const int an = set.tv ? 9 : 3, ad = set.tv ? 16 : 4;           /* the whole signal fills a TV of this shape */
    int pw = (int)((int64_t)ph * w * an / ((int64_t)h * ad));
    if (pw < N) pw = N;
    if (pw > 8192) pw = 8192;
    if (ph > 8192) ph = 8192;
    const int x0 = (w - pw) / 2 + set.right * w / 200, y0 = (h - ph) / 2 + set.down * h / 200;
    steps(pw, sx, px); steps(ph, sy, py);
    static uint32_t line[2][8192]; int is[2] = { -1, -1 };
    for (int y = 0; y < ph; ++y) {
        const int oy = y0 + y;
        if (oy < 0 || oy >= h) continue;
        for (int k = 0; k <= (py[y] != 0); ++k) {
            const int r = sy[y] + k;
            if (is[r & 1] == r) continue;
            is[r & 1] = r;
            for (int x = 0; x < pw; ++x) {
                const uint8_t *s = &from[r * N + sx[x]];
                line[r & 1][x] = px[x] ? mix(PAL[set.color][s[0]], PAL[set.color][s[1]], px[x]) : PAL[set.color][s[0]];
            }
        }
        const uint32_t *a = line[sy[y] & 1], *b = line[~sy[y] & 1];
        uint32_t *o = out + (size_t)oy * (size_t)pitch;
        const int lo = x0 < 0 ? -x0 : 0, hi = x0 + pw > w ? w - x0 : pw;
        if (py[y]) for (int x = lo; x < hi; ++x) o[x0 + x] = mix(a[x], b[x], py[y]);
        else if (hi > lo) memcpy(o + x0 + lo, a + lo, (size_t)(hi - lo) * 4);
    }
    if (frame) for (int y = 0; y < ph; ++y) for (int x = 0; x < pw; ++x) {
        if (y >= 3 && y < ph - 3 && x >= 3 && x < pw - 3) { x = pw - 4; continue; }
        const int ox = x0 + x, oy = y0 + y;
        if (ox >= 0 && ox < w && oy >= 0 && oy < h) out[(size_t)oy * (size_t)pitch + (size_t)ox] = 0xffffff;
    }
}

/* ---- HDMI ---- */
/* The standard TV timings, for a converter that doesn't say what it takes */
static const struct drm_mode_modeinfo TIMING[] = {
    { .clock = 27000, .hdisplay = 720, .hsync_start = 736, .hsync_end = 798, .htotal = 858, .vdisplay = 480, .vsync_start = 489, .vsync_end = 495, .vtotal = 525,
      .vrefresh = 60, .flags = DRM_MODE_FLAG_NHSYNC | DRM_MODE_FLAG_NVSYNC, .type = DRM_MODE_TYPE_USERDEF, .name = "720x480" },
    { .clock = 74250, .hdisplay = 1280, .hsync_start = 1390, .hsync_end = 1430, .htotal = 1650, .vdisplay = 720, .vsync_start = 725, .vsync_end = 730, .vtotal = 750,
      .vrefresh = 60, .flags = DRM_MODE_FLAG_PHSYNC | DRM_MODE_FLAG_PVSYNC, .type = DRM_MODE_TYPE_USERDEF, .name = "1280x720" },
    { .clock = 148500, .hdisplay = 1920, .hsync_start = 2008, .hsync_end = 2052, .htotal = 2200, .vdisplay = 1080, .vsync_start = 1084, .vsync_end = 1089, .vtotal = 1125,
      .vrefresh = 60, .flags = DRM_MODE_FLAG_PHSYNC | DRM_MODE_FLAG_PVSYNC, .type = DRM_MODE_TYPE_USERDEF, .name = "1920x1080" },
};
struct out { uint32_t conn, crtc, fb[2], handle[2]; uint32_t *map[2]; size_t size; int pitch, back, flipping, stale; int64_t flip_at; struct drm_mode_modeinfo mode; };
static struct out outs[2];
static int drm = -1, n_outs;
static uint32_t *work;                            /* drawn here, then copied: the HDMI memory is slow to work in */

static int xioctl(int fd, unsigned long r, void *a) { int e; do e = ioctl(fd, r, a); while (e < 0 && errno == EINTR); return e; }
static int drm_open(void)
{
    for (int i = 0; i < 8; ++i) {
        char p[32]; snprintf(p, sizeof p, "/dev/dri/card%d", i);
        const int fd = open(p, O_RDWR | O_CLOEXEC | O_NONBLOCK);
        if (fd < 0) continue;
        struct drm_mode_card_res r = { 0 };
        if (!xioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &r) && r.count_connectors && r.count_crtcs) { say("HDMI is %s", p); return fd; }
        close(fd);
    }
    return -1;
}
static void out_free(struct out *o)
{
    for (int i = 0; i < 2; ++i) {
        if (o->map[i]) munmap(o->map[i], o->size);
        if (o->fb[i]) xioctl(drm, DRM_IOCTL_MODE_RMFB, &o->fb[i]);
        if (o->handle[i]) { struct drm_mode_destroy_dumb d = { o->handle[i] }; xioctl(drm, DRM_IOCTL_MODE_DESTROY_DUMB, &d); }
    }
    memset(o, 0, sizeof *o);
}
static int out_show(struct out *o)
{
    struct drm_mode_crtc c = { .set_connectors_ptr = (uintptr_t)&o->conn, .count_connectors = 1, .crtc_id = o->crtc, .fb_id = o->fb[o->back], .mode_valid = 1, .mode = o->mode };
    return xioctl(drm, DRM_IOCTL_MODE_SETCRTC, &c);
}
static int out_start(struct out *o)
{
    for (int i = 0; i < 2; ++i) {
        struct drm_mode_create_dumb c = { .width = o->mode.hdisplay, .height = o->mode.vdisplay, .bpp = 32 };
        if (xioctl(drm, DRM_IOCTL_MODE_CREATE_DUMB, &c)) return -1;
        o->handle[i] = c.handle; o->size = c.size; o->pitch = (int)c.pitch / 4;
        struct drm_mode_fb_cmd f = { .width = c.width, .height = c.height, .pitch = c.pitch, .bpp = 32, .depth = 24, .handle = c.handle };
        if (xioctl(drm, DRM_IOCTL_MODE_ADDFB, &f)) return -1;
        o->fb[i] = f.fb_id;
        struct drm_mode_map_dumb m = { .handle = c.handle };
        if (xioctl(drm, DRM_IOCTL_MODE_MAP_DUMB, &m)) return -1;
        void *p = mmap(0, c.size, PROT_READ | PROT_WRITE, MAP_SHARED, drm, (off_t)m.offset);
        if (p == MAP_FAILED) return -1;
        o->map[i] = p; memset(p, 0, c.size);
    }
    return out_show(o);
}
/* What is plugged in now, and start on it. Returns 1 if a converter or TV has said what it takes. */
static int outs_find(void)
{
    uint32_t conns[16], crtcs[16], taken = 0;
    struct drm_mode_card_res r = { .connector_id_ptr = (uintptr_t)conns, .count_connectors = 16, .crtc_id_ptr = (uintptr_t)crtcs, .count_crtcs = 16 };
    struct out want[2]; int n = 0, told = 0;
    memset(want, 0, sizeof want);
    if (xioctl(drm, DRM_IOCTL_MODE_GETRESOURCES, &r)) return 0;
    for (unsigned i = 0; i < r.count_connectors && i < 16 && n < 2; ++i) {
        static struct drm_mode_modeinfo modes[256];
        uint32_t encs[8];
        struct drm_mode_get_connector c = { .connector_id = conns[i] };
        if (xioctl(drm, DRM_IOCTL_MODE_GETCONNECTOR, &c) || c.connection != 1) continue;   /* asks the TV afresh */
        if (c.count_modes > 256) c.count_modes = 256;
        if (c.count_encoders > 8) c.count_encoders = 8;
        c.modes_ptr = (uintptr_t)modes; c.encoders_ptr = (uintptr_t)encs; c.count_props = 0;
        if (xioctl(drm, DRM_IOCTL_MODE_GETCONNECTOR, &c) || c.connection != 1) continue;
        if (c.count_modes > 256) c.count_modes = 256;
        const struct drm_mode_modeinfo *m = 0, *best = 0, *hd = 0;
        for (unsigned k = 0; k < c.count_modes; ++k) {
            if (modes[k].flags & DRM_MODE_FLAG_INTERLACE) continue;
            if (modes[k].type & DRM_MODE_TYPE_PREFERRED && !m) { m = &modes[k]; told = 1; }
            if (modes[k].hdisplay == 720 && modes[k].vdisplay == 480 && !best) best = &modes[k];
            if (modes[k].hdisplay == 1280 && modes[k].vdisplay == 720 && !hd) hd = &modes[k];
        }
        if (set.output) m = &TIMING[set.output - 1];
        else m = best ? best : hd ? hd : m ? m : &TIMING[0];       /* 480 lines, what an old TV draws; or 720, light work for a Pi 3 */
        uint32_t can = 0;
        for (unsigned k = 0; k < c.count_encoders; ++k) { struct drm_mode_get_encoder e = { .encoder_id = encs[k] }; if (!xioctl(drm, DRM_IOCTL_MODE_GETENCODER, &e)) can |= e.possible_crtcs; }
        for (unsigned k = 0; k < r.count_crtcs && k < 16; ++k) if (can & ~taken & 1u << k) {
            taken |= 1u << k; want[n].conn = conns[i]; want[n].crtc = crtcs[k]; want[n].mode = *m; ++n; break;
        }
    }
    int same = n == n_outs;
    for (int i = 0; i < n && same; ++i) same = want[i].conn == outs[i].conn && want[i].crtc == outs[i].crtc && !memcmp(&want[i].mode, &outs[i].mode, sizeof want[i].mode);
    if (same) return told;
    for (int i = 0; i < n_outs; ++i) out_free(&outs[i]);
    n_outs = 0;
    size_t most = 0;
    for (int i = 0; i < n; ++i) {
        outs[n_outs] = want[i];
        say("HDMI connector %u: %ux%u at %u%s", want[i].conn, want[i].mode.hdisplay, want[i].mode.vdisplay, want[i].mode.vrefresh, told ? "" : " (nothing on the cable said what it takes)");
        if (out_start(&outs[n_outs])) { say("can't start it: %s", strerror(errno)); out_free(&outs[n_outs]); continue; }
        const size_t s = (size_t)outs[n_outs].pitch * outs[n_outs].mode.vdisplay * 4;
        if (s > most) most = s;
        ++n_outs;
    }
    if (most) { free(work); work = malloc(most); if (!work) exit(1); }
    dirty = 1;
    return told;
}
static void outs_events(void)
{
    char b[1024]; const ssize_t n = read(drm, b, sizeof b);
    for (ssize_t i = 0; i + (ssize_t)sizeof(struct drm_event) <= n;) {
        struct drm_event e; memcpy(&e, b + i, sizeof e);
        if (e.type == DRM_EVENT_FLIP_COMPLETE) { struct drm_event_vblank v; memcpy(&v, b + i, sizeof v); if (v.user_data < 2) outs[v.user_data].flipping = 0; }
        if (!e.length) break;
        i += e.length;
    }
}
static int outs_draw(void)                        /* 1: some output still has to draw */
{
    int left = 0;
    if (dirty) { for (int i = 0; i < n_outs; ++i) outs[i].stale = 1; dirty = 0; }
    for (int i = 0; i < n_outs; ++i) {
        struct out *o = &outs[i];
        if (!o->stale) continue;
        if (o->flipping && now_ms() - o->flip_at < 500) { left = 1; continue; }
        o->back ^= 1;
        picture(work, o->mode.hdisplay, o->mode.vdisplay, o->pitch);
        memcpy(o->map[o->back], work, (size_t)o->pitch * o->mode.vdisplay * 4);
        struct drm_mode_crtc_page_flip f = { .crtc_id = o->crtc, .fb_id = o->fb[o->back], .flags = DRM_MODE_PAGE_FLIP_EVENT, .user_data = (uint64_t)i };
        o->flipping = !xioctl(drm, DRM_IOCTL_MODE_PAGE_FLIP, &f);
        o->flip_at = now_ms();
        if (!o->flipping && out_show(o)) say("can't show the picture: %s", strerror(errno));
        o->stale = 0;
    }
    return left;
}
/* No HDMI driver: the plain picture memory the Pi's own firmware may have left, better than a black screen */
static struct { uint32_t *map; int w, h, pitch, bgr; } plain;
static void plain_open(void)
{
    const int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    struct fb_var_screeninfo v; struct fb_fix_screeninfo f;
    if (fd < 0) return;
    if (!ioctl(fd, FBIOGET_VSCREENINFO, &v) && !ioctl(fd, FBIOGET_FSCREENINFO, &f) && v.bits_per_pixel == 32) {
        void *p = mmap(0, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (p != MAP_FAILED) { plain.map = p; plain.w = (int)v.xres; plain.h = (int)v.yres; plain.pitch = (int)f.line_length / 4; plain.bgr = v.red.offset == 0; work = malloc((size_t)f.line_length * v.yres); }
    }
    close(fd);
    if (plain.map && work) say("no HDMI driver, using the firmware's %dx%d picture", plain.w, plain.h);
    else plain.map = 0;
}

/* ---- a USB keyboard, a page turner, the Pi's own power button ---- */
static struct { int fd, no; } keys[16];
static void keys_scan(void)
{
    for (int no = 0; no < 32; ++no) {
        int room = -1, have = 0;
        for (int i = 0; i < COUNT(keys); ++i) { if (keys[i].fd >= 0 && keys[i].no == no) have = 1; if (keys[i].fd < 0 && room < 0) room = i; }
        if (have || room < 0) continue;
        char p[40]; snprintf(p, sizeof p, "/dev/input/event%d", no);
        const int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) { keys[room].fd = fd; keys[room].no = no; }
    }
}
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void key(int code, int held)
{
    switch (code) {
    case KEY_EQUAL: case KEY_KPPLUS:   set.size = clamp(set.size + 1, 50, 130); break;
    case KEY_MINUS: case KEY_KPMINUS:  set.size = clamp(set.size - 1, 50, 130); break;
    case KEY_LEFT:  set.right = clamp(set.right - 1, -50, 50); break;
    case KEY_RIGHT: set.right = clamp(set.right + 1, -50, 50); break;
    case KEY_UP:    set.down = clamp(set.down - 1, -50, 50); break;
    case KEY_DOWN:  set.down = clamp(set.down + 1, -50, 50); break;
    default:
        if (held) return;
        switch (code) {
        case KEY_SPACE: case KEY_ENTER: case KEY_KPENTER: case KEY_PAGEUP: case KEY_PAGEDOWN: change(1); return;
        case KEY_0: set.show = 0; change_later(); return;
        case KEY_1: case KEY_2: set.show = code == KEY_1 ? 1 : 2; if (!shown || !wanted(shown)) change(0); return;
        case KEY_C: set.color = (set.color + 1) % 3; break;
        case KEY_A: set.tv ^= 1; break;
        case KEY_T: frame ^= 1; break;
        case KEY_S: {
            FILE *f = fopen("/run/settings.new", "w");
            if (!f) return;
            settings_write(f); fclose(f);
            say("saving the settings: %s", system("/bin/save-settings") ? "failed" : "done");
            return;
        }
        case KEY_POWER: say("power button"); if (system("poweroff -f")) { } return;
        default: return;
        }
    }
    dirty = 1;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--defaults")) { settings_write(stdout); return 0; }
    setvbuf(stderr, 0, _IOLBF, 0);
    settings_read(argc > 1 ? argv[1] : "/run/settings.txt");
    if (set.smax < set.smin) set.smax = set.smin;
    for (int i = 0; i < COUNT(keys); ++i) keys[i].fd = -1;
    const int64_t start = now_ms();
    int64_t scan = 0, look = 0, words = 0;
    int told = 0;
    change_later();
    for (;;) {
        int64_t t = now_ms();
        if (drm < 0 && !plain.map) {
            if ((drm = drm_open()) < 0 && t - start > 15000) plain_open();
            dirty = 1;
        }
        /* a converter switched on later: look again until one has said what it takes, then now and then */
        if (drm >= 0 && t >= look) { told = outs_find(); look = now_ms() + (told ? 10000 : 3000); }
        if (t >= scan) { scan = t + 500; boxes_scan(); keys_scan(); }
        for (int i = 0; i < COUNT(boxes); ++i) if (boxes[i].used) {
            struct box *b = &boxes[i];
            if (b->bad ? t - b->asked >= 300 : t - b->asked >= 1000) { box_ask(b, b->bad || !b->pictures ? 2 : 1); b->bad = 0; }
        }
        if (!shown || !wanted(shown)) { struct box *was = shown; for (int i = 0; i < COUNT(boxes); ++i) if (wanted(&boxes[i])) { change(0); break; } if (was && shown == was) { shown = 0; dirty = 1; } }
        else if (t >= change_at) change(0);
        if (!shown && t >= words) { words = t + 1000; dirty = 1; }           /* the words may have changed */

        int busy = 0;
        if (drm >= 0) busy = outs_draw();
        else if (plain.map && dirty) {
            dirty = 0; picture(work, plain.w, plain.h, plain.pitch);
            if (plain.bgr) for (int i = 0; i < plain.pitch * plain.h; ++i) { const uint32_t c = work[i]; work[i] = (c & 0xff00) | c >> 16 | (c & 0xff) << 16; }
            memcpy(plain.map, work, (size_t)plain.pitch * (size_t)plain.h * 4);
        }
        struct pollfd p[COUNT(boxes) + COUNT(keys) + 1]; int who[COUNT(p)], n = 0;
        if (drm >= 0) { p[n].fd = drm; who[n++] = -1; }
        for (int i = 0; i < COUNT(boxes); ++i) if (boxes[i].used) { p[n].fd = boxes[i].fd; who[n++] = i; }
        for (int i = 0; i < COUNT(keys); ++i) if (keys[i].fd >= 0) { p[n].fd = keys[i].fd; who[n++] = 100 + i; }
        for (int i = 0; i < n; ++i) { p[i].events = POLLIN; p[i].revents = 0; }
        if (poll(p, (nfds_t)n, busy ? 20 : 100) <= 0) continue;
        for (int i = 0; i < n; ++i) {
            if (!p[i].revents) continue;
            if (who[i] < 0) outs_events();
            else if (who[i] < 100) { if (p[i].revents & (POLLERR | POLLHUP | POLLNVAL)) box_drop(&boxes[who[i]]); else box_read(&boxes[who[i]]); }
            else {
                struct input_event e[32]; const ssize_t got = read(p[i].fd, e, sizeof e);
                if (got <= 0) { if (got == 0 || errno != EAGAIN) { close(p[i].fd); keys[who[i] - 100].fd = -1; } continue; }
                for (ssize_t k = 0; k < got / (ssize_t)sizeof *e; ++k) if (e[k].type == EV_KEY && e[k].value) key(e[k].code, e[k].value == 2);
            }
        }
    }
}
