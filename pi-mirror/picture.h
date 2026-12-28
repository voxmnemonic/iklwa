/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * What the TV shows: the FM-1's screen on a canvas that is as big as the whole
 * TV picture, in FM-1 pixels, with the glitches and the mood drawn on it.
 * Then it is scaled up once. No full-screen flashes: they can make people ill. */
#include <math.h>

#define CW 900                                    /* the canvas at most: 50 % size on a wide TV */
#define CH 500
static uint32_t rnd_s = 0x9e3779b9;
static uint32_t rnd(void) { rnd_s ^= rnd_s << 13; rnd_s ^= rnd_s >> 17; return rnd_s ^= rnd_s << 5; }
static int rin(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

static const uint32_t PAL[3][8] = {
    { 0, 0xd60006, 0xffb096, 0xffffff, 0x286eff, 0xd60006, 0xd60006, 0xd60006 },
    { 0, 0xff3c28, 0xffbea5, 0xffffff, 0x5a96ff, 0xff3c28, 0xff3c28, 0xff3c28 },
    { 0, 0xfff0e4, 0xfff0e4, 0xffffff, 0x96beff, 0xfff0e4, 0xfff0e4, 0xfff0e4 },
};
static uint32_t mix(uint32_t a, uint32_t b, uint32_t w)     /* w of 256 parts are b */
{
    return (((a & 0xff00ff) * (256 - w) + (b & 0xff00ff) * w) >> 8 & 0xff00ff) | (((a & 0xff00) * (256 - w) + (b & 0xff00) * w) >> 8 & 0xff00);
}

/* The Pi's four cores share the drawing, in strips of rows that start on a multiple of 4 */
struct strips { void (*f)(void *, int, int); void *arg; int rows; };
static struct strips job;
static pthread_barrier_t go, done;
static void strip(int k) { const int q = (job.rows + 15) / 16 * 4, a = k * q, b = a + q > job.rows ? job.rows : a + q; if (a < b) job.f(job.arg, a, b); }
static void *helper(void *k) { for (;;) { pthread_barrier_wait(&go); strip((int)(intptr_t)k); pthread_barrier_wait(&done); } return 0; }
static void in_strips(void (*f)(void *, int, int), void *arg, int rows)
{
    static int ready;
    if (!ready) {
        ready = 1; pthread_barrier_init(&go, 0, 4); pthread_barrier_init(&done, 0, 4);
        for (intptr_t k = 1; k < 4; ++k) { pthread_t t; if (pthread_create(&t, 0, helper, (void *)k)) exit(1); }
    }
    job = (struct strips){ f, arg, rows };
    pthread_barrier_wait(&go); strip(0); pthread_barrier_wait(&done);
}

/* ---- glitches ---- */
enum { G_NONE, G_TEAR, G_ROLL, G_MELT, G_TWITCH };
static struct { int kind; int64_t from; int len; uint8_t old[N * N]; } gl;
static void glitch_start(int kind, const uint8_t *old, int64_t now)
{
    if (kind != G_TWITCH) memcpy(gl.old, old, sizeof gl.old);
    gl.kind = kind; gl.from = now;
    gl.len = kind == G_TEAR ? 800 : kind == G_ROLL ? 900 : kind == G_MELT ? 1500 : rin(120, 260);
}
static void put_ui(uint8_t *c, int w, int h, int ux, int uy, const uint8_t *px)
{
    memset(c, 0, (size_t)w * (size_t)h);
    for (int y = 0; y < N; ++y) if (y + uy >= 0 && y + uy < h) memcpy(c + (y + uy) * w + ux, px + y * N, N);
}
static void shift_row(uint8_t *r, int w, int by)
{
    if (by >= w || by <= -w) return;
    if (by > 0) { memmove(r + by, r, (size_t)(w - by)); memset(r, 0, (size_t)by); }
    else if (by < 0) { memmove(r, r - by, (size_t)(w + by)); memset(r + w + by, 0, (size_t)-by); }
}
/* bands torn sideways, a few of them inverted or turned to static; e is how hard, 0 to 1 */
static void tear(uint8_t *c, int w, int h, int ux, float e)
{
    const int n = (int)(14 * e) + 1;
    for (int i = 0; i < n; ++i) {
        const int y = rin(0, h - 1), t = rin(1, 5 + (int)(26 * e)), by = (int)(rin(-80, 80) * e), what = rin(0, 99);
        for (int k = y; k < y + t && k < h; ++k) {
            uint8_t *r = c + k * w;
            shift_row(r, w, by + (k & 1 ? (int)(4 * e) : 0));
            if (what < 10) { if (t < 14) for (int x = ux < 0 ? 0 : ux; x < ux + N && x < w; ++x) r[x] = !r[x]; }
            else if (what < 22 * e) for (int x = 0; x < w; ++x) { if ((rnd() & 7) < 3) r[x] = rnd() & 1 ? 1 : 2; }
            else if (what < 34) for (int x = 0; x < w; ++x) if (r[x] == 1) r[x] = 2;
        }
    }
    for (int i = 0; i < (int)(7 * e); ++i) {               /* blocks that landed in the wrong place */
        const int bw = 8 * rin(2, 9), bh = 8 * rin(1, 3);
        if (bw >= w || bh >= h) continue;
        const int sx = rin(0, w - bw - 1), sy = rin(0, h - bh - 1), dx = rin(0, w - bw - 1), dy = rin(0, h - bh - 1);
        for (int k = 0; k < bh; ++k) memmove(c + (dy + k) * w + dx, c + (sy + k) * w + sx, (size_t)bw);
    }
}
static void glitched(uint8_t *c, int w, int h, int ux, int uy, const uint8_t *px, int64_t now)
{
    static uint8_t other[CW * CH];
    const float t = (float)(now - gl.from) / (float)gl.len;
    if (gl.kind == G_NONE || t >= 1 || t < 0) { gl.kind = G_NONE; put_ui(c, w, h, ux, uy, px); return; }
    const uint32_t keep = rnd_s;
    rnd_s = (uint32_t)(gl.from * 2654435761u) ^ (uint32_t)((now - gl.from) / 55 + 1) * 0x85ebca6bu;   /* it jumps, about 18 times a second */
    if (!rnd_s) rnd_s = 1;
    const float e = 1 - fabsf(2 * t - 1);
    if (gl.kind == G_TWITCH) { put_ui(c, w, h, ux, uy, px); tear(c, w, h, ux, .22f); }
    else if (gl.kind == G_MELT) {                          /* the old one runs down and off, the new one is behind it */
        put_ui(c, w, h, ux, uy, px); put_ui(other, w, h, ux, uy, gl.old);
        uint32_t s = (uint32_t)gl.from | 1; int late = 20;
        for (int x = 0; x < w; ++x) {
            if (x % 3 == 0) { s = s * 1664525u + 1013904223u; late += (int)(s >> 24) % 9 - 4; if (late < 0) late = 0; if (late > 44) late = 44; }
            float d = t * 1.45f - (float)late / 100;
            const int fall = d <= 0 ? 0 : (int)(d * d * (float)h * 1.05f);
            for (int y = h - 1; y >= 0; --y) {
                const int from = y - fall;
                if (from >= 0) c[y * w + x] = other[from * w + x];
                else if (from > -3 && fall) c[y * w + x] = 2;     /* its hot edge */
            }
        }
        if (e > .5f && rin(0, 2) == 0) tear(c, w, h, ux, .15f);
    } else {
        put_ui(c, w, h, ux, uy, px); put_ui(other, w, h, ux, uy, gl.old);
        for (int y = 0; y < h;) {                          /* the new one breaks in, band by band */
            int k = rin(2, 26); const int old = rin(0, 99) >= (int)(t * 130 - 15);
            for (; k-- && y < h; ++y) if (old) memcpy(c + y * w, other + y * w, (size_t)w);
        }
        if (gl.kind == G_ROLL) {                           /* the picture loses its hold and rolls */
            const int by = (int)((1 - (1 - t) * (1 - t)) * 2 * (float)h) % h;
            memcpy(other, c, (size_t)w * (size_t)h);
            for (int y = 0; y < h; ++y) {
                const int from = (y + by) % h;
                memcpy(c + y * w, other + from * w, (size_t)w);
                if (from < 16) { memset(c + y * w, 0, (size_t)w); for (int x = 0; x < w; ++x) if (!(rnd() & 7)) c[y * w + x] = 1; }
                shift_row(c + y * w, w, (int)(e * 16 * sinf((float)y * .05f + t * 20)));
            }
            tear(c, w, h, ux, e * .4f);
        } else tear(c, w, h, ux, e);
    }
    rnd_s = keep;
}

/* ---- the mood: embers, smoke, afterglow, a dark frame, grain ---- */
#define AW (CW / 4 + 3)
#define AH (CH / 4 + 3)
static float smoke_at[64][64];                    /* noise that wraps round */
static float noise(float x, float y)
{
    const float fx = floorf(x), fy = floorf(y); float u = x - fx, v = y - fy;
    const int i = (int)fx & 63, j = (int)fy & 63, i1 = (i + 1) & 63, j1 = (j + 1) & 63;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    return (smoke_at[j][i] * (1 - u) + smoke_at[j][i1] * u) * (1 - v) + (smoke_at[j1][i] * (1 - u) + smoke_at[j1][i1] * u) * v;
}
static uint32_t trail[CW * CH];
static uint8_t dark[CW * CH], grain[1 << 14], a[AH][AW], b[AH][AW], sm[AH][AW];
struct mood_now { uint32_t *c; int w, h, level; uint32_t fade, br, seed; float s; };
static void mood_glow(void *v, int from, int to)
{
    const struct mood_now *q = v; const int w = q->w; uint32_t *c = q->c; const uint32_t fade = q->fade;
    for (int y = from; y < to; ++y) {                          /* the afterglow, and how much light is where */
        uint32_t *p = c + y * w, *t = trail + y * w;
        for (int x = 0; x < w; ++x) {
            const uint32_t o = mix(0, t[x], fade), n = p[x];
            uint32_t r = n >> 16 & 255, g = n >> 8 & 255, l = n & 255;
            if ((o >> 16 & 255) > r) r = o >> 16 & 255;
            if ((o >> 9 & 127) > g) g = o >> 9 & 127;          /* it cools to red */
            if ((o >> 1 & 127) > l && l) l = o >> 1 & 127;
            p[x] = t[x] = r << 16 | g << 8 | l;
            if (!((x ^ y) & 1)) a[y / 4][x / 4] = (uint8_t)(a[y / 4][x / 4] + (r >> 3));     /* 8 of 16 pixels, 31 each */
        }
    }
}
static void mood_smoke(void *v, int from, int to)
{
    const struct mood_now *q = v; const int aw = q->w / 4 + 2; const float s = q->s;
    for (int y = from; y < to; ++y) for (int x = 0; x < aw; ++x) {         /* smoke, rising */
        const float X = (float)x * .07f, Y = (float)y * .09f;
        const float n = noise(X + s * .05f, Y + s * .16f) * .55f + noise(X * 2.3f - s * .07f, Y * 2.1f + s * .27f + 9) * .3f + noise(X * 5 + 31, Y * 4.4f + s * .5f) * .15f;
        const float v = (n - .38f) * 2.6f;
        sm[y][x] = (uint8_t)(v < 0 ? 0 : v > 1 ? 255 : v * 255);
    }
}
static void mood_light(void *v, int from, int to)
{
    const struct mood_now *q = v; const int w = q->w, level = q->level; uint32_t *c = q->c;
    const uint32_t glow = level == 2 ? 74 : 44, haze = level == 2 ? 46 : 22, veil = level == 2 ? 74 : 34, br = q->br;
    const int gr = level == 2 ? 26 : 13;
    for (int y = from; y < to; ++y) {
        uint32_t *p = c + y * w; const uint8_t *d = dark + y * w;
        const int j = y >> 2; const uint32_t fy = (uint32_t)(y & 3);
        const uint32_t at = (q->seed + (uint32_t)y) * 2654435761u >> 12;
        for (int x = 0; x < w; ++x) {
            const int i = x >> 2; const uint32_t fx = (uint32_t)(x & 3);
#define SOFT(m) (((m[j][i] * (4 - fx) + m[j][i + 1] * fx) * (4 - fy) + (m[j + 1][i] * (4 - fx) + m[j + 1][i + 1] * fx) * fy) >> 4)
            const uint32_t g = SOFT(a) * glow >> 8, k = SOFT(sm), z = k * haze >> 8, v = 256 - (k * veil >> 8), m = (d[x] * br >> 8) + 1;
            const int z1 = ((grain[(at + (uint32_t)x * 7) & (COUNT(grain) - 1)] - 128) * gr) >> 7;
            const uint32_t n = p[x];
            int R = (int)((((n >> 16 & 255) * v >> 8) + g + z) * m >> 8), G = (int)((((n >> 8 & 255) * v >> 8) + (g * 5 >> 4) + (z * 5 >> 4)) * m >> 8), B = (int)((((n & 255) * v >> 8) + (g >> 4) + (z >> 3)) * m >> 8);
            R += z1 + (R >> 5) * (z1 >> 1) / 4; G += (z1 * G) >> 6; B += (z1 * B) >> 6;
            p[x] = (uint32_t)(R < 0 ? 0 : R > 255 ? 255 : R) << 16 | (uint32_t)(G < 0 ? 0 : G > 255 ? 255 : G) << 8 | (uint32_t)(B < 0 ? 0 : B > 255 ? 255 : B);
        }
    }
}
static void mood(uint32_t *c, int w, int h, int level, int64_t now)
{
    static int tw, th, tl; static int64_t last; static float breath = 1;
    if (!smoke_at[0][0]) { for (int i = 0; i < 64 * 64; ++i) smoke_at[i / 64][i % 64] = (float)(rnd() % 1000 + 1) / 1000; for (int i = 0; i < COUNT(grain); ++i) grain[i] = (uint8_t)(((rnd() & 255) + (rnd() & 255)) / 2); }
    if (tw != w || th != h || tl != level) {
        tw = w; th = h; tl = level; memset(trail, 0, sizeof trail);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {      /* corners go dark */
            const float dx = 2 * (float)x / (float)w - 1, dy = 2 * (float)y / (float)h - 1;
            float d = 1 - (level == 2 ? .62f : .38f) * powf((dx * dx + dy * dy) / 2, 1.3f);
            dark[y * w + x] = (uint8_t)(d < 0 ? 0 : d * 255);
        }
    }
    const float dt = last && now - last < 200 ? (float)(now - last) : 33, s = (float)(now % 3600000) / 1000;
    last = now;
    struct mood_now q = { c, w, h, level, (uint32_t)(256 * powf(level == 2 ? .80f : .66f, dt / 33)), 0, rnd(), s };
    /* a candle in the room: slow, uneven, never a flicker one could count */
    const float want = 1 - (level == 2 ? .20f : .10f) * noise(s * .9f, 7.5f) - (level == 2 ? .06f : .03f) * noise(s * 3.1f, 21.5f);
    breath += (want - breath) * fminf(1, dt / 120);
    const int aw = w / 4 + 2, ah = h / 4 + 2;
    q.br = (uint32_t)(breath * 256);
    memset(a, 0, sizeof a);
    in_strips(mood_glow, &q, h);
    for (int k = 0; k < 3; ++k) {                          /* spread it */
        for (int y = 0; y < ah; ++y) for (int x = 0; x < aw; ++x)
            b[y][x] = (uint8_t)((a[y][x > 1 ? x - 2 : 0] + a[y][x ? x - 1 : 0] + a[y][x] + a[y][x + 1 < aw ? x + 1 : x] + a[y][x + 2 < aw ? x + 2 : aw - 1]) * 51 >> 8);
        for (int y = 0; y < ah; ++y) for (int x = 0; x < aw; ++x)
            a[y][x] = (uint8_t)((b[y > 1 ? y - 2 : 0][x] + b[y ? y - 1 : 0][x] + b[y][x] + b[y + 1 < ah ? y + 1 : y][x] + b[y + 2 < ah ? y + 2 : ah - 1][x]) * 51 >> 8);
    }
    in_strips(mood_smoke, &q, ah);
    in_strips(mood_light, &q, h);
}

/* ---- all of it, scaled to the output ---- */
struct look { int color, size, right, down, tv, mood, frame; };
/* An output pixel covers one canvas pixel, or parts of two: which, and how much of the second.
 * The FM-1's screen starts at x0 and is `size` long; it starts at `pad` on the canvas. */
static void steps(int out, int x0, int size, int pad, int most, uint16_t *src, uint16_t *part)
{
    for (int i = 0; i < out; ++i) {
        const int64_t p = (int64_t)(i - x0) * N + (int64_t)pad * size;
        const int a = (int)(p / size), over = (int)(p + N - (int64_t)(a + 1) * size);
        src[i] = (uint16_t)(a < 0 ? 0 : a >= most ? most - 1 : a);
        part[i] = (uint16_t)(over > 0 && a >= 0 && a < most - 1 ? over * 256 / N : 0);
    }
}
struct scale { const uint32_t *cv; int cw, w, pitch; uint32_t *out; const uint16_t *sx, *sy, *fx, *fy; };
static void scale_rows(void *v, int from, int to)
{
    const struct scale *q = v; const uint32_t *cv = q->cv; const int cw = q->cw, w = q->w, pitch = q->pitch; uint32_t *out = q->out;
    const uint16_t *sx = q->sx, *sy = q->sy, *fx = q->fx, *fy = q->fy;
    uint32_t line[2][8192]; int is[2] = { -1, -1 };
    for (int y = from; y < to; ++y) {
        for (int k = 0; k <= (fy[y] != 0); ++k) {
            const int r = sy[y] + k;
            if (is[r & 1] == r) continue;
            is[r & 1] = r;
            const uint32_t *s = cv + r * cw; uint32_t *l = line[r & 1];
            for (int x = 0; x < w; ++x) l[x] = fx[x] ? mix(s[sx[x]], s[sx[x] + 1], fx[x]) : s[sx[x]];
        }
        const uint32_t *a = line[sy[y] & 1], *b = line[~sy[y] & 1]; const uint32_t f = fy[y];
        uint32_t *o = out + (size_t)y * (size_t)pitch;
        if (f) for (int x = 0; x < w; ++x) o[x] = mix(a[x], b[x], f);
        else memcpy(o, a, (size_t)w * 4);
    }
}
static void picture(uint32_t *out, int w, int h, int pitch, const uint8_t *px, const struct look *set, int64_t now)    /* pitch in pixels */
{
    static uint8_t ci[CW * CH]; static uint32_t cv[CW * CH];
    static uint16_t sx[8192], sy[8192], fx[8192], fy[8192];
    if (w > 8192 || h > 8192) return;
    int ph = h * set->size / 100;
    const int whole = (ph + N / 2) / N * N;
    if (whole && abs(ph - whole) * 25 <= N) ph = whole;           /* nearly a whole step: exactly one, and sharp */
    if (ph < N) ph = N;
    const int an = set->tv ? 9 : 3, ad = set->tv ? 16 : 4;         /* the whole signal fills a TV of this shape */
    int pw = (int)((int64_t)ph * w * an / ((int64_t)h * ad));
    if (pw < N) pw = N;
    const int x0 = (w - pw) / 2 + set->right * w / 200, y0 = (h - ph) / 2 + set->down * h / 200;
    /* the canvas: from the TV's top left corner, or the screen's where that is further out */
    const int ux = x0 > 0 ? (x0 * N + pw - 1) / pw : 0, uy = y0 > 0 ? (y0 * N + ph - 1) / ph : 0;
    int cw = ux + ((w - x0) * N + pw - 1) / pw + 1, ch = uy + ((h - y0) * N + ph - 1) / ph + 1;
    if (cw < ux + N) cw = ux + N;
    if (ch < uy + N) ch = uy + N;
    if (cw > CW) cw = CW;
    if (ch > CH) ch = CH;
    if (ux + N > cw || uy + N > ch) return;
    glitched(ci, cw, ch, ux, uy, px, now);
    uint32_t pal[8];
    for (int i = 0; i < 8; ++i) {                          /* warmer: green up a little, blue down */
        const uint32_t p = PAL[set->color][i]; uint32_t r = p >> 16, g = p >> 8 & 255, b = p & 255;
        if (set->mood) { g += r * (uint32_t)set->mood / 24; if (g > r && i != 4) g = r; b = b * (uint32_t)(10 - 2 * set->mood) / 10; if (g > 255) g = 255; }
        pal[i] = r << 16 | g << 8 | b;
    }
    for (int i = 0; i < cw * ch; ++i) cv[i] = pal[ci[i] & 7];
    if (set->mood) mood(cv, cw, ch, set->mood, now);
    if (set->frame) for (int i = 0; i < N; ++i) cv[uy * cw + ux + i] = cv[(uy + N - 1) * cw + ux + i] = cv[(uy + i) * cw + ux] = cv[(uy + i) * cw + ux + N - 1] = 0xffffff;
    steps(w, x0, pw, ux, cw, sx, fx); steps(h, y0, ph, uy, ch, sy, fy);
    struct scale q = { cv, cw, w, pitch, out, sx, sy, fx, fy };
    in_strips(scale_rows, &q, h);
}
