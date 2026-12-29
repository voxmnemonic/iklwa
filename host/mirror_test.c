/* Host test: firmware/fm1_mirror.h. What the page would draw from the messages
 * must be what went to the LCD, through a slow, often full USB queue. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fm1.h"
#include "instrument.h"
#include "velvet/vs_engine.h"
int fm1_screen_pending(void);
uint32_t fm1_flash_size(void) { return 0; }
int fm1_flash_read(uint32_t o, void *d, size_t n) { (void)o; memset(d, 0xff, n); return 0; }
int fm1_flash_erase(uint32_t o) { (void)o; return -1; }
int fm1_flash_write(uint32_t o, const void *d, size_t n) { (void)o; (void)d; (void)n; return -1; }
void fm1_controls_init(void) {}
static struct fm1_controls panel;
void fm1_controls_read(struct fm1_controls *c) { *c = panel; }
void fm1_led_set(unsigned k, int on) { (void)k; (void)on; }
void fm1_screen_init(void) {}
int fm1_screen_pending(void) { return 0; }
void fm1_screen_fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static uint16_t lcd[240 * 240];
int fm1_screen_submit(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t *p, size_t c) { (void)x; (void)w; (void)h; memcpy(lcd + y * 240, p, c * 2); return 0; }
static uint32_t host_ms, host_us;
uint32_t fm1_millis(void) { return host_ms + ++host_us / 64; }   /* time passes, or mr_task would go on for ever */
void fm1_audio_stats_read(struct fm1_audio_stats *s) { memset(s, 0, sizeof *s); }
int fm1_midi_send(const uint8_t *m, size_t n) { (void)m; (void)n; return 0; }
int fm1_ble_set_role(enum fm1_ble_role r) { (void)r; return 0; }
int fm1_ble_scan(void) { return 0; }
int fm1_ble_connect(unsigned i) { (void)i; return 0; }
int fm1_ble_disconnect(void) { return 0; }
int fm1_ble_forget_bonds(void) { return 0; }
void fm1_ble_get_status(struct fm1_ble_status *s) { memset(s, 0, sizeof *s); }
int fm1_ble_get_device(unsigned i, struct fm1_ble_device *d) { (void)i; memset(d, 0, sizeof *d); return -1; }
int fm1_bluetooth_configure(unsigned f) { (void)f; return 0; }
void fm1_bluetooth_get_status(struct fm1_bluetooth_status *s) { memset(s, 0, sizeof *s); }
int groove_master_update(unsigned adc) { (void)adc; return 0; }
unsigned fm1_engine_output_level(void) { return 100; }

/* the page */
static uint8_t far_px[240 * 240];
static int room;                                        /* messages the queue takes before it is full */
static unsigned got, got_bytes, wrong;
int fm1_midi_send_port(unsigned port, const uint8_t *m, size_t n)
{
    if (port != FM1_MIDI_USB) return -1;
    if (room <= 0) return -2;
    --room; ++got; got_bytes += (unsigned)n;
    if (n < 9 || n > 128 || m[0] != 0xf0 || memcmp(m + 1, "\x7dVMI", 4) || m[n - 1] != 0xf7 || m[5] >= 30) { ++wrong; return 0; }
    unsigned at = m[5] * 1920u, pos = at + m[6] + m[7] * 128u, ink = 1;
    for (size_t i = 8; i < n - 1; ++i) {
        unsigned t = m[i], run = 6, bits = t;
        if (t > 127) { ++wrong; return 0; }
        if (t > 0x78) { ink = t - 0x78; continue; }
        if (t & 0x40) { unsigned k = t & 31; run = k < 20 ? k + 1 : (k - 18) * 20; bits = 0; }
        for (unsigned j = 0; j < run; ++j, ++pos) {
            if (pos >= at + 1920) { ++wrong; return 0; }
            unsigned d = t & 0x40 ? (t & 0x20 ? ink : 0) : (bits >> (5 - j) & 1 ? ink : 0);
            far_px[pos] = (uint8_t)(d ^ (pos >= at + 240 ? far_px[pos - 240] : 0));
        }
    }
    return 0;
}
#include "../firmware/screen.c"
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); return 1; } } while (0)

static int same(const uint16_t *want)
{
    for (int i = 0; i < 240 * 240; ++i) if (far_px[i] > 1 || far_px[i] != (want[i] != 0)) return 0;
    return 1;
}
static void drain(void) { for (int i = 0; i < 4000; ++i) { room = 1; mr_task(fm1_millis()); } room = 0; }
static void ask(unsigned v) { const uint8_t m[3] = { 0xb9, 109, (uint8_t)v }; vs_device_midi(m, 3); }

int main(void)
{
    static uint16_t want[240 * 240];
    groove_screen_init();
    for (int i = 0; i < 50; ++i) { host_ms += 5; room = 9; groove_screen_control(); }
    CHECK(!got, "nothing is sent until the page asks");
    /* the code: random pictures, shaken and inverted */
    ask(2); room = 0;
    for (int k = 0; k < 400; ++k) {
        ask(1);
        for (int i = 0; i < 12; ++i)
            vs_gfx_rect((int)(vs_gfx_rand() % 240), (int)(vs_gfx_rand() % 240), (int)(vs_gfx_rand() % 90), (int)(vs_gfx_rand() % 40), (uint8_t)(vs_gfx_rand() % 2));
        if (k % 5 == 0) for (int i = 0; i < 3000; ++i) vs_gfx_pixel((int)(vs_gfx_rand() % 240), (int)(vs_gfx_rand() % 240), (uint8_t)(vs_gfx_rand() % 2));
        vs_crt_state.shake = k % 7 ? 0 : (int)(vs_gfx_rand() % 13) - 6;
        vs_crt_state.invert = k % 11 == 0;
        for (unsigned b = 0; b < N_BANDS; ++b) band_now[b] = band_hash(b);
        for (int y = 0; y < 240; ++y) vs_gfx_row_rgb565(y, &want[y * 240]);
        if (k % 3) { room = (int)(vs_gfx_rand() % 40); for (int i = 0; i < 40; ++i) mr_task(fm1_millis()); }   /* changed half way */
        else { drain(); CHECK(!wrong, "every message is well formed"); CHECK(same(want), "random pictures arrive as they are"); }
    }
    vs_crt_state.shake = vs_crt_state.invert = 0;
    /* the real screens, playing, on a slow queue */
    vs_transport(1);
    got = got_bytes = 0;
    static int32_t audio[2 * 256];
    for (int t = 0; t < 6000; ++t) {
        host_ms += 5;
        if (t % 200 == 0) ask(1);
        panel.buttons = t % 500 > 480 ? 1u << (t / 500 % 8) : 0;      /* walk through the pages */
        if (t % 4 == 0) room = 1;
        vs_render(audio, 256);
        groove_screen_control();
        if (t % 997 == 996) { drain(); CHECK(same(lcd), "the page shows what the LCD shows"); }
    }
    drain();
    CHECK(!wrong && got, "well formed"); CHECK(same(lcd), "the page shows what the LCD shows, at the end");
    /* the page went away */
    for (int i = 0; i < 700; ++i) { host_ms += 5; room = 9; groove_screen_control(); }
    got = 0;
    for (int i = 0; i < 100; ++i) { host_ms += 5; room = 9; groove_screen_control(); }
    CHECK(!got, "it stops three seconds after the page last asked");
    ask(1); for (int i = 0; i < 100; ++i) { host_ms += 5; room = 9; groove_screen_control(); }
    CHECK(got, "and starts again"); got = 0;
    ask(0); host_ms += 5; groove_screen_control(); got = 0;
    for (int i = 0; i < 100; ++i) { host_ms += 5; room = 9; groove_screen_control(); }
    CHECK(!got, "stop stops it");
    printf("mirror_test: ok\n");
    return 0;
}
