/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * IKLwA: framebuffer, drawing primitives and bitmap font. */
#include "vs_gfx.h"

/* Built for size: this unit is otherwise -O2 (Build.ps1), which only the LCD's rows need */
#if defined(__clang__)
#define SMALL __attribute__((minsize, noinline))
#define VS_NO_UNROLL _Pragma("clang loop unroll(disable)")
#else
#define SMALL
#define VS_NO_UNROLL
#endif

uint8_t vs_fb[VS_STRIDE * VS_H] __attribute__((aligned(4)));
struct vs_crt vs_crt_state;

/* 5x8 glyphs for ASCII 0x20..0x5F, column-major, bit 0 at the top. */
static const uint8_t font[64][5];
/* the few lowercase letters the names use: b d o y u w */
static const uint8_t font_lower[6][5] = { {0x7F,0x48,0x44,0x44,0x38}, {0x38,0x44,0x44,0x48,0x7F}, {0x38,0x44,0x44,0x44,0x38}, {0x0C,0x50,0x50,0x50,0x3C}, {0x3C,0x40,0x40,0x20,0x7C}, {0x3C,0x40,0x30,0x40,0x3C} };
static const uint8_t *glyph(int ch)
{
    static const char lower[] = "bdoyuw";
    for (int i = 0; i < 6; ++i) if (ch == lower[i]) return font_lower[i];
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < 0x20 || ch > 0x5f) ch = '?';
    return font[ch - 0x20];
}
static const uint8_t font[64][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x56,0x20,0x50},{0x00,0x08,0x07,0x03,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x2A,0x1C,0x7F,0x1C,0x2A},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x80,0x70,0x30,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x00,0x60,0x60,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x72,0x49,0x49,0x49,0x46},{0x21,0x41,0x49,0x4D,0x33},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x31},{0x41,0x21,0x11,0x09,0x07},
    {0x36,0x49,0x49,0x49,0x36},{0x46,0x49,0x49,0x29,0x1E},{0x00,0x00,0x14,0x00,0x00},{0x00,0x40,0x34,0x00,0x00},
    {0x00,0x08,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x59,0x09,0x06},
    {0x3E,0x41,0x5D,0x59,0x4E},{0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x41,0x3E},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x41,0x51,0x73},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x1C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x26,0x49,0x49,0x49,0x32},
    {0x03,0x01,0x7F,0x01,0x03},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x03,0x04,0x78,0x04,0x03},{0x61,0x59,0x49,0x4D,0x43},{0x00,0x7F,0x41,0x41,0x41},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x41,0x7F},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
};

static uint32_t rng = 0x9e3779b9u;
SMALL uint32_t vs_gfx_rand(void)
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return rng;
}

static const int8_t sin64[65] = {
    0,3,6,9,12,16,19,22,25,28,31,34,37,40,43,46,49,51,54,57,60,63,65,68,71,73,76,78,81,83,85,88,
    90,92,94,96,98,100,102,104,106,107,109,111,112,113,115,116,117,118,120,121,122,122,123,124,
    125,125,126,126,126,127,127,127,127
};
SMALL int vs_gfx_isin(int phase)
{
    phase &= 255;
    if (phase < 64) return sin64[phase];
    if (phase < 128) return sin64[128 - phase];
    if (phase < 192) return -sin64[phase - 128];
    return -sin64[256 - phase];
}

SMALL void vs_gfx_clear(uint8_t c)
{
    for (int i = 0; i < VS_STRIDE * VS_H; ++i) vs_fb[i] = c ? 0xff : 0;
}
int vs_gfx_get(int x, int y) { return vs_fb[y * VS_STRIDE + (x >> 3)] >> (x & 7) & 1; }
SMALL void vs_gfx_pixel(int x, int y, uint8_t c)
{
    if ((unsigned)x >= VS_W || (unsigned)y >= VS_H) return;
    uint8_t *p = &vs_fb[y * VS_STRIDE + (x >> 3)];
    const int bit = 1 << (x & 7);
    *p = (uint8_t)(c ? *p | bit : *p & ~bit);
}
SMALL void vs_gfx_rect(int x, int y, int w, int h, uint8_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > VS_W) w = VS_W - x;
    if (y + h > VS_H) h = VS_H - y;
    if (w <= 0 || h <= 0) return;
    const int last = x + w - 1, n = (last >> 3) - (x >> 3);        /* whole bytes in between, the ends masked */
    unsigned m0 = 0xffu << (x & 7) & 0xffu;
    const unsigned m1 = 0xffu >> (7 - (last & 7)), v = c ? 0xffu : 0;
    if (!n) m0 &= m1;
    for (uint8_t *p = &vs_fb[y * VS_STRIDE + (x >> 3)]; h--; p += VS_STRIDE) {
        p[0] = (uint8_t)((p[0] & ~m0) | (v & m0));
        for (int i = 1; i < n; ++i) p[i] = (uint8_t)v;
        if (n) p[n] = (uint8_t)((p[n] & ~m1) | (v & m1));
    }
}
SMALL void vs_gfx_hline(int x, int y, int w, uint8_t c) { vs_gfx_rect(x, y, w, 1, c); }
SMALL void vs_gfx_vline(int x, int y, int h, uint8_t c) { vs_gfx_rect(x, y, 1, h, c); }
SMALL void vs_gfx_frame(int x, int y, int w, int h, uint8_t c)
{
    vs_gfx_hline(x, y, w, c); vs_gfx_hline(x, y + h - 1, w, c);
    vs_gfx_vline(x, y, h, c); vs_gfx_vline(x + w - 1, y, h, c);
}
SMALL void vs_gfx_line(int x0, int y0, int x1, int y1, uint8_t c)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        vs_gfx_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* bold: each font pixel one pixel wider, one more pixel between letters */
SMALL static int text(int x, int y, const char *s, uint8_t c, int scale, int bold)
{
    for (; *s; ++s) {
        const uint8_t *g = glyph((unsigned char)*s);
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 8; ++row)
                if (g[col] >> row & 1)
                    vs_gfx_rect(x + col * scale, y + row * scale, scale + bold, scale, c);
        x += 6 * scale + bold;
    }
    return x;
}
int vs_gfx_text(int x, int y, const char *s, uint8_t c, int scale) { return text(x, y, s, c, scale, 0); }
int vs_gfx_text_bold(int x, int y, const char *s, uint8_t c, int scale) { return text(x, y, s, c, scale, 1); }
SMALL int vs_gfx_text_bold_width(const char *s, int scale)
{
    int n = 0; while (s[n]) ++n;
    return n ? n * (6 * scale + 1) - scale : 0;
}
SMALL int vs_gfx_text_width(const char *s, int scale)
{
    int n = 0; while (s[n]) ++n;
    return n ? n * 6 * scale - scale : 0;
}
SMALL void vs_gfx_text_center(int cx, int y, const char *s, uint8_t c, int scale)
{
    vs_gfx_text(cx - vs_gfx_text_width(s, scale) / 2, y, s, c, scale);
}

/* Which color each pixel of a row ends up: 1 = ink. The edge pixel fills in where a shaken row moved away. */
static int shown(int y, int x)
{
    x -= vs_crt_state.shake;
    return vs_gfx_get(x < 0 ? 0 : x >= VS_W ? VS_W - 1 : x, y) != vs_crt_state.invert;
}
void vs_gfx_row_rgb565(int y, uint16_t *out)
{
    for (int x = 0; x < VS_W; ++x) out[x] = !shown(y, x) ? 0 : x + y * 4 < vs_crt_state.blue ? 5 << 11 | 27 << 5 | 31 : 214 >> 3 << 11 | 6 >> 3;
}

/* The same as 0 and 1, a byte a pixel, each one XOR the pixel above it (above = 0: as it is). For the mirror. */
void vs_gfx_row_diff(int y, int above, uint8_t *out)
{
    const uint8_t *p = &vs_fb[y * VS_STRIDE], *q = above ? p - VS_STRIDE : 0;
    VS_NO_UNROLL
    for (int x = 0; x < VS_W; ++x) {
        int sx = x - vs_crt_state.shake;
        if (sx < 0) sx = 0;
        if (sx >= VS_W) sx = VS_W - 1;
        out[x] = (uint8_t)((q ? p[sx >> 3] ^ q[sx >> 3] : p[sx >> 3] ^ -vs_crt_state.invert) >> (sx & 7) & 1);
    }
}

#if !defined(__GCC_PI32V2__)   /* host and browser only */
void vs_gfx_row_rgba(int y, uint8_t *out)
{
    for (int x = 0; x < VS_W; ++x, out += 4) {
        const int ink = shown(y, x);
        const int blue = ink && x + y * 4 < vs_crt_state.blue;
        out[0] = blue ? 40 : ink ? 214 : 0; out[1] = blue ? 110 : 0; out[2] = blue ? 255 : ink ? 6 : 0; out[3] = 255;
    }
}
#endif
