/* Host test: notes played on KEYS while recording. They land on the step they
 * were played on, are as long as the key was held, and play back that way. */
#include <stdio.h>
#include <string.h>
#include "../engine/vs_engine.c"
#include "../ui/vs_ui.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); ++fails; } } while (0)
static const uint8_t white[16] = { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26 }, black[3] = { 1, 3, 5 };
static uint32_t now; static struct vs_input in; static int32_t buf[256];
static void block(void) { static int n; vs_render(buf, 128); now += 3; if (++n % 4 == 0) vs_ui_update(&in, now); }
static void ms(int n) { for (int i = 0; i < n; i += 3) block(); }
static void tap(int b) { in.buttons |= 1u << b; ms(24); in.buttons = 0; ms(24); }
static double at(void) { return tick ? (double)tick - (double)countdown / current_step_len : 0; }   /* in steps since PLAY */
static void until(double s) { while (at() < s) block(); }
static struct vs_pattern *p;
/* from the top: hold white key k from step a to step b, then let the loop come round */
static void play(int t, int k, double a, double b)
{
    vs_transport(0); ms(60); memset(p->steps, 0, sizeof p->steps); memset(p->ext, 0, sizeof p->ext);
    in.keys = 1u << black[t]; ms(24); in.keys = 0; ms(24);
    vs_transport(1); ms(6); until(a); in.keys = 1u << white[k]; until(b); in.keys = 0; ms(24);
}
static int notes(int t) { int n = 0; for (int i = 0; i < VS_MAX_STEPS; ++i) n += p->steps[t][i] & VS_STEP_ON; return n; }
/* how many steps of the next time round the gate is open for */
static double sounds(int t, int len)
{
    double from = ((int)at() / len + 1) * len, open = 0; until(from + 0.02);
    while (at() < from + len - 0.02) { double w = at(); block(); if (voice[t].gate_left > 0) open += at() - w; }
    return open;
}
int main(void)
{
    vs_engine_init(); vs_ui_init(0); vs_engine_new_project(); p = &st.pattern[0];
    ms(24); in.buttons = 1u << VS_B_PLAY; ms(24); in.buttons = 0; ms(24);      /* clears the boot words */
    vs_mparam_set(VS_M_SWING, 0); for (int t = 0; t < 3; ++t) { p->length[t] = 16; vs_param_set((unsigned)t, VS_GATE, 127); }
    tap(VS_B_EDIT); tap(VS_B_REC);
    static const struct { double a, b; int step, len; } c[] = {
        { 4.1, 4.4, 4, 1 }, { 4.1, 8.0, 4, 4 }, { 3.7, 8.1, 4, 4 }, { 2.2, 10.7, 2, 9 }, { 0.1, 15.9, 0, 16 }, { 14.1, 18.0, 14, 4 } };
    for (int t = 0; t < 2; ++t) for (unsigned i = 0; i < sizeof c / sizeof *c; ++i) {
        play(t, 3, c[i].a, c[i].b);
        const int s = c[i].step, l = (p->ext[t][s] & 31) + 1;
        const double h = sounds(t, 16);
        printf("track %d, held %.1f to %.1f: %d note, step %d on %d, length %d, sounds %.2f\n", t, c[i].a, c[i].b, notes(t), s, p->steps[t][s] & VS_STEP_ON, l, h);
        CHECK(notes(t) == 1 && (p->steps[t][s] & VS_STEP_ON) && p->steps[t][s] >> 4 == 3, "not on its step");
        CHECK(l == c[i].len, "length %d, not %d", l, c[i].len);
        CHECK(h > c[i].len - 0.3 && h < c[i].len + 0.3, "it sounds for %.2f steps", h);
    }
    /* the key's own sound is not cut short by the step it was just written to */
    play(0, 3, 4.1, 4.4); vs_transport(0); ms(60); memset(p->steps, 0, sizeof p->steps);
    vs_transport(1); ms(6); until(4.1); in.keys = 1u << white[3]; ms(24); int hits = hit_count[0]; until(9.5);
    CHECK(hit_count[0] == (uint8_t)hits && voice[0].live, "a held key was struck again"); in.keys = 0; ms(24);
    /* longer than the loop: the whole loop, struck once each time round */
    play(0, 3, 4.1, 30); CHECK((p->ext[0][4] & 31) == 15 && notes(0) == 1, "held past the loop: length %d", (p->ext[0][4] & 31) + 1);
    /* 32 steps or more: until the next note */
    p->length[0] = 64; play(0, 3, 4.1, 44); CHECK((p->ext[0][4] & 31) == VS_LEN_HOLD, "40 steps: %d", p->ext[0][4] & 31); p->length[0] = 16;
    /* a second key takes over: the first is as long as it was heard */
    vs_transport(0); ms(60); memset(p->steps, 0, sizeof p->steps); memset(p->ext, 0, sizeof p->ext); p->ext[0][2] = vs_bend_ext(0, 2);
    vs_transport(1); ms(6); until(2.1); in.keys = 1u << white[1]; until(5.1); in.keys |= 1u << white[5]; until(6.1); in.keys = 1u << white[5]; until(9.0); in.keys = 0; ms(24);
    CHECK((p->ext[0][2] & 31) == 2 && (p->ext[0][5] & 31) == 3, "legato: %d and %d", (p->ext[0][2] & 31) + 1, (p->ext[0][5] & 31) + 1);
    CHECK(vs_bend_level(p->ext[0][2]) == 2, "the step lost its bend");
    /* STOP with the key down leaves the length as it was then */
    play(0, 3, 4.1, 6.9); in.keys = 1u << white[3]; vs_transport(0); ms(60); in.keys = 0; ms(24);
    vs_transport(1); ms(6); until(1.1); in.keys = 1u << white[3]; until(4.0); vs_transport(0); ms(300); int was = p->ext[0][1]; vs_transport(1); ms(6); until(9); in.keys = 0; ms(24);
    CHECK(was == 2 && p->ext[0][1] == 2, "STOP: %d, then %d", was, p->ext[0][1]);
    /* DRONE holds until the next one, as ever */
    play(2, 3, 4.1, 5.0); CHECK((p->ext[2][4] & 31) == VS_LEN_HOLD, "DRONE: %d", p->ext[2][4] & 31);
    if (fails) { printf("%d failed\n", fails); return 1; }
    puts("recording: all checks passed"); return 0;
}
