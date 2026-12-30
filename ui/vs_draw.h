/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * The synth's screens: CUdGEL's pages in negative, included by vs_ui.c.
 * Only drawing lives here: the panel logic, pages and controls are in vs_ui.c.
 *
 * Red on black. Its own flourishes: notes sit in the grid at their pitch, the
 * lane under it shows what CUdGEL's KICK takes away, the TANK is a vessel
 * that fills with the tail, and her eyes open on every kick. */
#define BG    C_BG      /* black */
#define INK   C_INK     /* red */

/* --- basics --- */
static void dotted(int x, int y, int w)
{
    for (int i = 0; i < w; i += 3) vs_gfx_pixel(x + i, y, INK);
}
static void frame2(int x, int y, int w, int h, uint8_t c)
{
    vs_gfx_frame(x, y, w, h, c); vs_gfx_frame(x + 1, y + 1, w - 2, h - 2, c);
}
static int bold_right(int xr, int y, const char *s, uint8_t c, int scale)
{
    return vs_gfx_text_bold(xr - vs_gfx_text_bold_width(s, scale), y, s, c, scale);
}
/* A framed tag, or a solid one when on. Returns its width. */
static int chip(int x, int y, const char *s, int on, int scale)
{
    int w = vs_gfx_text_bold_width(s, scale) + 6, h = 8 * scale + 4;
    if (on) vs_gfx_rect(x, y, w, h, INK);
    else vs_gfx_frame(x, y, w, h, INK);
    vs_gfx_text_bold(x + 3, y + 2, s, on ? BG : INK, scale);
    return w;
}
/* One flat bar: an outline, filled to the value. */
static void bar(int x, int y, int w, int h, int v, int max, uint8_t c)
{
    frame2(x, y, w, h, c);
    int f = max > 0 ? v * w / max : 0;
    if (f > w) f = w;
    if (f > 0) vs_gfx_rect(x, y, f, h, c);
}

/* Battery ADC readings for an empty and a full cell (a guess until it is
 * measured: about 3.5 V and 4.15 V through a 1:2 divider on a 3.3 V ADC).
 * The GLOBAL page shows the live reading. */
#define VS_BAT_EMPTY 540
#define VS_BAT_FULL  645
/* A black banner, rotting a little: static specks and a row or two shoved
 * sideways now and then, as on CORRUPT (which shoves harder). */
static void glitch_rows(int y0, int y1, int n, int amp);
static void banner_rot(int y0, int y1, int x1)
{
    for (int i = 0; i < 24; ++i) vs_gfx_pixel((int)(vs_gfx_rand() % (unsigned)x1), y0 + (int)(vs_gfx_rand() % (unsigned)(y1 - y0)), BG);
    if ((vs_gfx_rand() & 3u) == 0) glitch_rows(y0, y1, 1, 3);
}
static int ducked(void) { return vs_duck_view() > 70u; }
/* Header: small heavy type on the left, the eye and the tempo on the right. */
static void top(const char *left, uint32_t now)
{
    unsigned pf = vs_perf_now();
    if (ui.view == VIEW_PUNCH) pf &= VS_PERF_DESCENT | VS_PERF_WAIL;   /* the lane page lights its own three */
    if (pf) {                                    /* a move is on: its name takes the page's place up here */
        static const char *const mv[5] = { "BLOOM", "ENTOMB", "DROWN", "DESCENT", "WAIL" };
        char m[32] = "";
        if (pf & VS_PERF_WAIL) pf |= 16u;
        for (int i = 0; i < 5; ++i) if (pf >> i & 1u) { if (m[0]) scat(m, "+", sizeof m); scat(m, mv[i], sizeof m); }
        vs_gfx_rect(0, 0, 166, 15, INK);
        if (vs_gfx_text_bold_width(m, 1) < 160) vs_gfx_text_bold(4, 4, m, BG, 1); else vs_gfx_text(4, 4, m, BG, 1);
    } else vs_gfx_text_bold(4, 4, left, INK, 1);
    char b[8]; sint(b, vs_state()->mparam[VS_M_TEMPO], 1);
    int w = vs_gfx_text_bold_width(b, 1);
    vs_gfx_text_bold(VS_W - 4 - w, 4, b, INK, 1);
    int ex = VS_W - 4 - w - 10, ey = 7;          /* the eye: open and blinking while running */
    if (ui.bat16) {                              /* the battery: four bars, the last one blinks when low */
        int lv = (ui.bat16 / 16 - VS_BAT_EMPTY) * 4 / (VS_BAT_FULL - VS_BAT_EMPTY) + 1;
        lv = lv < 0 ? 0 : (lv > 4 ? 4 : lv);
        int bx = ex - 5 - 23;
        vs_gfx_frame(bx, 3, 17, 9, INK); vs_gfx_rect(bx + 17, 5, 2, 5, INK);
        if (lv > 1 || (now / 400) & 1)
            for (int i = 0; i < (lv ? lv : 1); ++i) vs_gfx_rect(bx + 2 + i * 4, 5, 3, 5, INK);
    }
    {   /* the link: two rings, joined once CUdGEL is heard; they fill on a hit */
        int on = vs_linked(), lx = ex - 5 - 42;
        vs_gfx_frame(lx, 4, 8, 7, INK); vs_gfx_frame(lx + (on ? 6 : 10), 4, 8, 7, INK);
        if (on && ducked()) { vs_gfx_rect(lx + 2, 6, 4, 3, INK); vs_gfx_rect(lx + 8, 6, 4, 3, INK); }
    }
    vs_gfx_hline(ex - 5, ey, 11, INK);
    if (vs_running() && (now / 120) % 16 != 0) {
        vs_gfx_rect(ex - 2, ey - 2, 5, 5, INK); vs_gfx_rect(ex - 1, ey - 1, 3, 3, BG); vs_gfx_pixel(ex, ey, INK);
    }
    vs_gfx_hline(0, 15, VS_W, INK);
}

/* --- In plain words, what a knob does: the footer says it for the one turned
 * last. One string after another (a table of pointers would cost flash), 33
 * letters at most. */
static const char knob_words[] =
    /* 0: the sound entries, as BASS has them */
    "WAVE OF THE FIRST OSCILLATOR\0"
    "ROOT PITCH OF THE TRACK\0"
    "ADDS HISS\0"
    "SLIDES BETWEEN TOUCHING NOTES\0"
    "WAVE OF THIS OSCILLATOR\0"
    "ITS PITCH, IN SEMITONES\0"
    "A LITTLE OUT OF TUNE: THICKER\0"
    "HOW LOUD IT IS\0"
    "LOWER IS DARKER, HIGHER BRIGHTER\0"
    "WHISTLE AT THE CUTOFF\0"
    "HOW FAR F.ENV MOVES THE CUTOFF\0"
    "HOW MUCH THE DUCK DARKENS IT\0"
    "TIME FOR THE FILTER TO OPEN\0"
    "TIME TO FALL TO F.SUSTAIN\0"
    "FILTER LEVEL WHILE NOTE IS HELD\0"
    "FILTER FADE AFTER THE NOTE\0"
    "TIME TO FADE IN\0"
    "TIME TO FALL TO SUSTAIN\0"
    "LEVEL WHILE THE NOTE IS HELD\0"
    "FADE OUT AFTER THE NOTE ENDS\0"
    "HOW HARD IT HITS THE DISTORTION\0"
    "KIND OF DISTORTION\0"
    "CHARACTER OF THAT DISTORTION\0"
    "MAKES THE DISTORTION LOPSIDED\0"
    "HOW MUCH GOES TO THE CHORUS\0"
    "HOW MUCH GOES TO THE TANK REVERB\0"
    "HOW FAR THE KICK PUSHES IT DOWN\0"
    "HOW MUCH ACCENTS STAND OUT\0"
    "TRACK VOLUME\0"
    "LEFT TO RIGHT\0"
    "NOTE LENGTH WITHIN ITS STEP\0"
    "REMOVES LOW END\0"
    /* 32: LEAD: TABLE, SCAN, OSC 2's OFFSET, the filter's TYPE */
    "WHICH SET OF 8 WAVES\0"
    "WHERE IN THE TABLE IT PLAYS\0"
    "HOW THE STEPS TRAVEL\0"
    "HOW FAR THEY GO, UP OR DOWN\0"
    "EACH NOTE STARTS OFF BY THIS MUCH\0"
    "HOW LONG IT TAKES TO COME BACK\0"
    "READS FURTHER ON THAN OSC 1\0"
    "WHICH PART OF THE SOUND IT KEEPS\0"
    /* 40: DRONE: STACK, FM, MOTION */
    "THE CHORD IT STACKS ON A NOTE\0"
    "WIDER, AND SLIGHTLY OUT OF TUNE\0"
    "FM PITCH: SETS THE OVERTONES\0"
    "HOW MUCH FM: MORE IS BRIGHTER\0"
    "SLOW PITCH WANDER\0"
    "FM FEEDBACK: EDGE, THEN NOISE\0"
    "SPEED OF THE BREATHING\0"
    "HOW DEEP IT BREATHES\0"
    "ADDS A BREATH OF NOISE\0"
    "ROCKS IT SIDE TO SIDE\0"
    /* 50: the effects, then GLOBAL, in vs_mparam order */
    "HOW FAST IT SWIRLS\0"
    "HOW STRONGLY IT WOBBLES\0"
    "MONO TO WIDE STEREO\0"
    "CHORUS VOLUME\0"
    "SEPARATE ECHOES TO SMOOTH REVERB\0"
    "TAIL LENGTH. PAST 100% IT GROWS\0"
    "SMALL SPACE TO LARGE\0"
    "DARKER OR THINNER WITH EACH PASS\0"
    "OVERDRIVE INSIDE THE TAIL\0"
    "KIND OF OVERDRIVE. CLEAN: NONE\0"
    "TAIL DRIFTS IN PITCH\0"
    "TAIL SINKS BELOW 0, CLIMBS ABOVE\0"
    "WHAT PUSHES THE SOUND DOWN\0"
    "HOW FAR IT DROPS\0"
    "HOW LONG IT TAKES TO COME BACK\0"
    "HOW MUCH THE TANK DUCKS TOO\0"
    "TANK REVERB VOLUME\0"
    "DISTORTION ON THE WHOLE MIX\0"
    "LOWER IS DARKER\0"
    "FINAL VOLUME\0"
    "SPEED IN BEATS PER MINUTE\0"
    "DELAYS EVERY SECOND STEP\0"
    "STEPS IN THE SELECTED TRACK\0"
    "PATTERN THAT PLAYS\0"
    /* 74: LFO */
    "WHICH SETTING IT MOVES\0"
    "HOW LONG ONE CYCLE TAKES\0"
    "HOW FAR, AND WHICH WAY\0"
    "HOW IT MOVES\0"
    /* 78: KEYS */
    "ROOT NOTE FOR ALL TRACKS\0"
    "WHICH NOTES THE KEYS PLAY\0"
    "MOVES THIS TRACK BY OCTAVES\0"
    "WHICH TRACK THE KEYS PLAY\0"
    /* 82: BEND */
    "THE BEND THE WHITE KEYS PAINT\0"
    "HOW FAR A HELD OCT KEY BENDS\0"
    "HOW LONG THE PITCH TAKES\0";
enum { HELP_M = 50, HELP_LFO = 74, HELP_KEY = 78, HELP_BEND = 82 };
static const char *help_at(int i) { const char *p = knob_words; while (i--) while (*p++) { } return p; }
static const char *help_sound(int t, int p)
{
    /* the first three pages: BASS's OSC 3 as its OSC 2, then LEAD's, DRONE's */
    static const uint8_t own[3][12] = { { 0, 1, 2, 3, 4, 5, 6, 7, 4, 5, 6, 7 }, { 32, 1, 33, 3, 34, 35, 36, 37, 38, 5, 6, 7 },
                                        { 40, 1, 41, 3, 42, 43, 44, 45, 46, 47, 48, 49 } };
    return help_at(p < 12 ? own[t][p] : t == VS_LEAD_T && p == VS_DUCKCUT ? 39 : p - 4);
}
/* the footer of a page of four knobs, or 0: no knob turned here yet */
static const char *knob_help(void)
{
    int k = ui.knob_focus;
    if (k > 3) return 0;
    switch (ui.view) {
    case VIEW_SOUND: return help_sound(ui.track, SOUND_P(k));
    case VIEW_FX: return help_at(HELP_M + ui.fx_page * 4 + k);
    case VIEW_GLO: return help_at(HELP_M + VS_M_TEMPO + k);
    case VIEW_LFO: return help_at(HELP_LFO + k);
    case VIEW_KEY: return help_at(HELP_KEY + k);
    case VIEW_BEND: return k < 3 ? help_at(HELP_BEND + k) : 0;
    default: return 0;
    }
}

static void bottom(uint32_t now, const char *hint)
{
    vs_gfx_rect(0, 224, VS_W, 16, BG);
    int x0 = 0;
    if (ui.live) { vs_gfx_rect(0, 225, 34, 15, INK); vs_gfx_text_bold(4, 229, "LIVE", BG, 1); x0 = 36; }
    if (ui.keys) { vs_gfx_rect(x0, 225, 34, 15, INK); vs_gfx_text_bold(x0 + 3, 229, "KEYS", BG, 1); x0 += 36; }
    if ((int32_t)(ui.notice_until - now) > 0 && ui.notice[0]) {     /* notices: a solid bar */
        vs_gfx_rect(x0, 225, VS_W - x0, 15, INK);
        vs_gfx_text_center((x0 + VS_W) / 2, 229, ui.notice, BG, 1);
    } else {
        vs_gfx_hline(0, 224, VS_W, INK);
        int w = vs_gfx_text_width(hint, 1), room = VS_W - x0;
        vs_gfx_text(w > room ? x0 + 2 : x0 + (room - w) / 2, 229, hint, INK, 1);
    }
}

/* --- She Who Weeps's words, typed out a letter at a time ---
 * wrap > 0: her line breaks become spaces and the text wraps at that many
 * characters, left-aligned at x (a flourish under a page); wrap == 0: her
 * own line breaks, centered. */
static void her_words(int x, int y, int lh, int max_lines, int wrap, uint8_t c, uint32_t now)
{
    int speaking;
    const char *say = she_says(now, &speaking);
    static const char *shown; static uint32_t shown_at;
    if (say != shown) { shown = say; shown_at = now; }
    int reveal = (int)((now - shown_at) / 40u);
    char ln[3][40]; int len[3] = { 0, 0, 0 }, nl = 0, brk = 0;
    if (max_lines > 3) max_lines = 3;
    for (const char *p = say; *p && nl < max_lines;) {          /* lay the whole line out first */
        if (*p == ' ' || *p == '\n') { brk |= *p == '\n'; ++p; continue; }
        int wl = 0;
        while (p[wl] && p[wl] != ' ' && p[wl] != '\n') ++wl;
        if (len[nl] && (wrap ? len[nl] + 1 + wl > wrap : brk)) { if (++nl >= max_lines) break; }
        else if (len[nl]) ln[nl][len[nl]++] = ' ';
        for (int k = 0; k < wl && len[nl] < 39; ++k) ln[nl][len[nl]++] = p[k];
        p += wl; brk = 0;
    }
    int lines = nl < max_lines ? nl + 1 : max_lines, left = reveal, cursor = 0;
    for (int i = 0; i < lines; ++i) {                            /* then show what is typed so far */
        int n = len[i] < left ? len[i] : (left > 0 ? left : 0);
        int lx = wrap ? x : VS_W / 2 - (len[i] * 6 - 1) / 2;
        ln[i][n] = 0;
        int ex = vs_gfx_text(lx, y + i * lh, ln[i], c, 1);
        if (!cursor && n < len[i]) {
            cursor = 1;
            if ((now / 120u) & 1u) vs_gfx_rect(ex, y + i * lh + 7, 5, 1, c);
        }
        left -= len[i];
    }
}

/* --- hits: a flash on every trigger, read from the engine's hit counter,
 * so quiet tracks flash too and long kicks don't stay lit --- */
static uint8_t hit_seen[VS_TRACKS]; static uint32_t hit_at[VS_TRACKS];
static void hits_update(uint32_t now)
{
    for (unsigned t = 0; t < VS_TRACKS; ++t) {
        uint8_t h = (uint8_t)vs_track_hits(t);
        if (h != hit_seen[t]) { hit_seen[t] = h; hit_at[t] = now; }
    }
}
static int hit_flash(int t, uint32_t now) { return hit_at[t] && now - hit_at[t] < 90u; }

struct row { const char *name; char value[12]; int v, max, locked; };

/* --- the live icon beside a sound page's band: what its four knobs do,
 * redrawn from the values shown (locks included). --- */
enum { IK_FM, IK_SEND, IK_OUT, IK_ADSR, IK_OPS, IK_FILTER = IK_OPS, IK_DIRT, IK_STACK, IK_MOTION, IK_VCO, IK_WAVE };
static const uint8_t page_icon[VS_TRACKS][3] = { { IK_VCO, IK_VCO, IK_VCO }, { IK_WAVE, IK_WAVE, IK_WAVE }, { IK_STACK, IK_FM, IK_MOTION } };
static const uint8_t rest_icon[6] = { IK_FILTER, IK_ADSR, IK_ADSR, IK_DIRT, IK_SEND, IK_OUT };
static int icon_wave(int w, int p)              /* one turn = 256, out +-100 */
{
    p &= 255;
    if (w == 3) return 100;                      /* level: an envelope alone */
    int x = p & 127, y = x * (128 - x) / 41;    /* sine, near enough */
    return p & 128 ? -y : y;
}
/* The picture voice's settings, and what each page's knobs set them to: a
 * table rather than code, which keeps the whole thing in a few hundred bytes. */
enum { P_AMP, P_F, P_W1, P_DEC, P_ATK, P_SUS, P_RELAT, P_REL, P_IDX, P_RAT, P_FDEC, P_FB, P_NZ, P_CLICK, P_UNI, NP };
static const int16_t icon_def[NP] = { 100, 192, 0, 250, 0, 0, 64, 256, 0, 16, 256, 0, 0, 0, 0 };
/* one setting: knob (K1-K4, or 4: none) times mul, shifted, plus add (bit 4 of sh: add is doubled) */
struct icon_op { uint8_t dk, mul, sh, add; };
#define IO(dst, k, mul, sh, add) { (uint8_t)((dst) | (k) << 5), (uint8_t)(int8_t)(mul), (uint8_t)((sh) | ((add) > 255 ? 16 : 0)), (uint8_t)((add) > 255 ? (add) / 2 : (add)) }
#define IC(dst, v) IO(dst, 4, 0, 0, v)
#define IDK(dst, k) IO(dst, k, 40, 7, 216)     /* a decay knob, as a per-point multiplier (Q8) */
static const struct icon_op icon_ops[] = {
    /* FM     */ IC(P_F, 128), IO(P_RAT, 0, 45, 5, 4), IO(P_IDX, 1, 2, 0, 0), IDK(P_FDEC, 2), IO(P_FB, 3, 1, 0, 0), IC(P_DEC, 252),
    /* SEND   */ IC(P_F, 256), IO(P_DEC, 1, 1, 2, 220), IC(P_CLICK, 100), IO(P_NZ, 1, 1, 0, 0), IO(P_IDX, 0, 1, 1, 0), IC(P_RAT, 2),
    /* OUT    */ IO(P_AMP, 0, 100, 7, 0), IO(P_RELAT, 2, 1, 2, 4), IC(P_REL, 120),
    /* ADSR   */ IC(P_UNI, 1), IC(P_W1, 3), IO(P_ATK, 0, 21, 7, 1), IDK(P_DEC, 1), IO(P_SUS, 2, 2, 0, 0), IC(P_RELAT, 44), IDK(P_REL, 3),
};
/* where each page's entries start, in IK_ order, and the end */
static const uint8_t icon_op0[] = { 0, 6, 12, 15, 22 };
_Static_assert(sizeof icon_ops / sizeof icon_ops[0] == 22 && sizeof icon_op0 == IK_OPS + 1, "icon_op0 out of step with icon_ops");

/* a track's filter response, its cutoff at point cp of 64 */
static void filter_pts(int t, int cp, int res, int k4, int8_t *o)
{
    const int type = t == VS_LEAD_T ? (k4 * VS_FTYPES) >> 7 : 0;
    for (int i = 0; i < 64; ++i) {
        int dd = i - cp, a = dd < 0 ? -dd : dd, hump = res * 60 / 127 * 4 / (4 + a), y = 40 + hump;
        if (type == 0) y -= dd > 0 ? dd * (t ? 5 : 9) : 0;              /* LOW: BASS's is the steeper */
        else if (type == 1) y -= a * 5;                                 /* BAND */
        else if (type == 2) y += dd < 0 ? dd * 5 : 0;                   /* HIGH */
        else if (type == 3) y = 40 - 480 / (4 + a);                     /* NOTCH */
        else y += hump;                                                 /* PEAK */
        o[i] = (int8_t)(y < -100 ? -100 : y > 100 ? 100 : y);
    }
}
static void icon_pts(int k, const struct row *r, uint32_t now, int8_t *o)
{
    if (k == IK_FILTER) {                       /* swept live by ENV AMT */
        filter_pts(ui.track, r[0].v / 2 + (r[2].v - 64) * (63 - (int)(now / 16u % 64u)) / 128, r[1].v, r[3].v, o);
        return;
    }
    int P[NP];
    for (int i = 0; i < NP; ++i) P[i] = icon_def[i];
    for (int j = icon_op0[k]; j < icon_op0[k + 1]; ++j) {
        const struct icon_op *op = &icon_ops[j];
        int src = op->dk >> 5;
        P[op->dk & 31] = (src < 4 ? r[src].v * (int8_t)op->mul >> (op->sh & 7) : 0) + (op->add << (op->sh >> 4));
    }
    if (P[P_RELAT] < 5) P[P_RELAT] = 64;        /* OUT's GATE at 0: no gate */
    int atk = P[P_ATK], sus = P[P_SUS], e = atk ? 0 : 256, ie = 256, p1 = (int)(now / 4u), pm = 0, prev = 0;
    uint32_t rng = 0x2545f491u + (now / 120u) * 2654435761u;
    for (int i = 0; i < 64; ++i) {
        if (i < atk) e = (i + 1) * 256 / atk;
        else if (i >= P[P_RELAT]) e = e * P[P_REL] >> 8;
        else e = sus + ((e - sus) * P[P_DEC] >> 8);
        int m = P[P_IDX] * ie >> 8; ie = ie * P[P_FDEC] >> 8;
        pm += P[P_F] * P[P_RAT] >> 4; p1 += P[P_F];
        int x = prev = icon_wave(P[P_W1], (p1 >> 4) + m * icon_wave(0, (pm >> 4) + (P[P_FB] * prev >> 7)) / 100);
        rng = rng * 1103515245u + 12345u;
        if (P[P_NZ]) x = (x * (128 - P[P_NZ]) + ((int)(rng >> 24) - 128) * 25 / 32 * P[P_NZ]) >> 7;
        int y = (x * e >> 8) * P[P_AMP] / 100 + (i ? 0 : P[P_CLICK]);
        if (P[P_UNI]) y = y * 2 - 100;
        o[i] = (int8_t)(y < -100 ? -100 : y > 100 ? 100 : y);
    }
}
static void thick(int x0, int y0, int x1, int y1, uint8_t c) { vs_gfx_line(x0, y0, x1, y1, c); vs_gfx_line(x0, y0 + 1, x1, y1 + 1, c); }
static void icon_box(int k, const struct row *r, uint32_t now, int x0, int y0, int w, int h)
{
    frame2(x0, y0, w, h, INK);
    if (k == IK_STACK) {                        /* the four layers at their heights */
        const int8_t *s = vs_shape_semis((unsigned)(r[0].v * VS_SHAPES) >> 7);
        for (int i = 0; i < 4; ++i) vs_gfx_rect(x0 + 5 + i * 2, y0 + h - 12 - s[i] * 13 / 24, w - 10 - i * 4 * r[2].v / 127, 2, INK);
        return;
    }
    int8_t pts[64];
    if (k == IK_DIRT) { vs_curve_request(ui.track); (void)vs_curve_read(pts); }
    else if (k == IK_MOTION) for (int i = 0; i < 64; ++i)   /* its slow swell, moving at RATE */
        pts[i] = (int8_t)(vs_gfx_isin(i * 5 + (int)(now * (unsigned)(r[0].v + 4) / 700u)) * r[1].v / 160 + (int)(vs_gfx_rand() % (unsigned)(1 + r[2].v / 6)));
    else if (k == IK_VCO) {                     /* its wave, as high and as loud as it is set */
        const int two = ui.sound_page != 0, lv = two ? r[3].v : 127, f = two ? 8 + r[1].v / 4 : 24;
        for (int i = 0; i < 64; ++i) pts[i] = (int8_t)(vs_vco_point((unsigned)(r[0].v * VS_VCOS) >> 7, (unsigned)(i * f / 8)) * lv / 127);
    } else if (k == IK_WAVE) {                  /* LEAD's second read of the table */
        int p = (int)vs_scan_now() + r[0].v - 64; p = p < 0 ? 0 : p > 127 ? 127 : p;
        for (int i = 0; i < 64; ++i) pts[i] = (int8_t)(vs_wave_point((unsigned)p, (unsigned)i * 2u) * r[3].v / 170);
    } else icon_pts(k, r, now, pts);
    int mid = y0 + h / 2, lx = -1, ly = 0;
    for (int i = 0; i < 64; ++i) {
        int x = x0 + 4 + i * (w - 9) / 63;
        int y = mid - pts[i] * (h / 2 - 5) / 100;
        if (lx >= 0) thick(lx, ly, x, y, INK);
        lx = x; ly = y;
    }
    if (k == IK_OUT) vs_gfx_rect(x0 + 3 + r[1].v * (w - 9) / 127, y0 + h - 4, 3, 2, INK);   /* PAN */
}
static void knob_card(uint32_t now);

/* what the kick takes away, over the last bar: a level that sags at each duck */
static void duck_lane(int x0, int y, int w)
{
    unsigned lane = vs_duck_lane();
    static const uint8_t rel[VS_DK_RELS] = { 1, 2, 3, 4, 6, 8, 12, 16 };      /* RELEASE in 32nds */
    const uint8_t *mp = vs_state()->mparam;
    int len = w * rel[(mp[VS_M_DKREL] * VS_DK_RELS) >> 7] / 32, since = 1 << 20;
    if (vs_running()) for (int s = 15; s >= 0; --s) if (lane >> s & 1u) { since = (16 - s) * w / 16; break; }   /* it wraps */
    for (int x = 0; x < w; ++x, ++since) {
        int s = x * 16 / w;
        if (vs_running() && (lane >> s & 1u) && (x == 0 || (x - 1) * 16 / w != s)) { since = 0; vs_gfx_rect(x0 + x, y + 21, 8, 2, INK); }
        int d = since < len ? 100 - since * 100 / (len ? len : 1) : 0;
        d = d * d / 100 * mp[VS_M_DKDEPTH] / 127;
        vs_gfx_vline(x0 + x, y + d * 16 / 100, 19 - d * 16 / 100, INK);
    }
}

/* --- SEQ: the selected track only --- */
/* A note in its step: solid, its name at the height of its pitch; the
 * DRONE's as lines, one for each layer of its stack */
static void stack_lines(int x, int y, int w, int note, int shape)
{
    if (!shape) shape = (vs_state()->param[VS_DRONE_T][VS_WAVE] * VS_SHAPES) >> 7;
    const int8_t *s = vs_shape_semis((unsigned)shape);
    for (int k = 0; k < 4; ++k) vs_gfx_rect(x, y + 22 - note * 3 / 4 - s[k] * 5 / 8 + (s[k] < 0 ? -2 : 0), w, 3, INK);
}
static void note_cell(int x, int y, int t, int note, int shape)
{
    if (t == VS_DRONE_T) { frame2(x, y, 26, 34, INK); stack_lines(x + 4, y, 22, note, shape); return; }
    char n[6]; vs_note_name((unsigned)t, (unsigned)note, n);
    vs_gfx_rect(x, y, 26, 34, INK);
    vs_gfx_text(x + 13 - vs_gfx_text_width(n, 1) / 2, y + 24 - note * 22 / 15, n, BG, 1);
}
static void held_cell(int x, int y, int t, int note, int shape, int wrapped, int last)
{
    int x0 = wrapped ? x : x - 5, w = wrapped ? 26 : 31, lw = last ? w - 4 : w;
    if (t == VS_DRONE_T) {
        vs_gfx_rect(x0, y, w, 34, BG);
        vs_gfx_rect(x0, y, w, 2, INK); vs_gfx_rect(x0, y + 32, w, 2, INK); if (last) vs_gfx_rect(x + 24, y, 2, 34, INK);
        stack_lines(x0, y, lw, note, shape);
    } else { vs_gfx_rect(x0, y, w, 34, INK); vs_gfx_rect(x0, y + 27 - note * 22 / 15, lw, 2, BG); }
}
/* The step whose note is still held at step st, on whichever 16 it started, or -1; *end: the last step it is held on */
static int held_from(const struct vs_pattern *p, int t, int st, int *end)
{
    for (int k = st; --k >= 0; )
        if (p->steps[t][k] & VS_STEP_ON) {
            const int l = p->ext[t][k] & 31;
            *end = l == 31 ? VS_MAX_STEPS : k + l;
            return st <= *end ? k : -1;
        }
    return -1;
}
static void draw_seq(uint32_t now)
{
    struct vs_state *s = vs_state();
    struct vs_pattern *p = pat();
    int t = ui.track, len = track_len(t), muted = s->mute >> t & 1;
    char b[40], n[8];
    scopy(b, "PAT ", sizeof b); snum(b, s->current + 1, 2, sizeof b);
    if (vs_pattern_pending() != 0xff && ((now / 200) & 1)) {
        scat(b, ">", sizeof b); snum(b, (int)vs_pattern_pending() + 1, 2, sizeof b);
    }
    scat(b, "   STEPS ", sizeof b); snum(b, ui.step_page * 16 + 1, 1, sizeof b);
    scat(b, "-", sizeof b); snum(b, ui.step_page * 16 + 16, 1, sizeof b);
    {   unsigned se, sb; vs_song_status(&se, &sb);
        if (se != 0xffu) { scat(b, "  S", sizeof b); snum(b, (int)se + 1, 1, sizeof b);
                           scat(b, ".", sizeof b); snum(b, (int)sb + 1, 1, sizeof b); } }
    top(b, now);

    /* the track, big; it flares (inverts) on a hit */
    int hit = !muted && hit_flash(t, now);
    int nw = 40 + vs_gfx_text_bold_width(vs_track_name((unsigned)t), 4);
    if (hit) vs_gfx_rect(0, 18, nw, 40, INK);
    sint(n, t + 1, 1);
    vs_gfx_text_bold(4, 24, n, hit ? BG : INK, 4);
    vs_gfx_text_bold(36, 24, vs_track_name((unsigned)t), hit ? BG : INK, 4);
    if (hit) banner_rot(18, 58, nw);
    if (ui.hold_key >= 0) {                                  /* a step held: how long its note is */
        const int l = (p->ext[ui.hold_track][ui.hold_step] & 31) + 1;
        if (l > 31) scopy(b, "HELD", sizeof b); else sint(b, l, 1);
        bold_right(VS_W - 4, 20, "LENGTH", INK, 1);
        chip(VS_W - 4 - vs_gfx_text_bold_width(b, 2) - 6, 33, b, 1, 2);
    } else if (ui.solo >> t & 1u) chip(VS_W - 4 - vs_gfx_text_bold_width("SOLO", 2) - 6, 26, "SOLO", 1, 2);
    else if (muted) chip(VS_W - 4 - vs_gfx_text_bold_width("MUTED", 2) - 6, 26, "MUTED", 1, 2);
    else {
        scopy(b, "TRACK ", sizeof b); snum(b, t + 1, 1, sizeof b); scat(b, "/3", sizeof b);
        bold_right(VS_W - 4, 28, b, INK, 1);
        scopy(b, "LEN ", sizeof b); snum(b, len, 1, sizeof b);
        bold_right(VS_W - 4, 42, b, INK, 1);
    }
    dotted(0, 60, VS_W);

    unsigned pos = vs_track_position((unsigned)t);
    uint64_t locked = 0;
    for (int k = 0; k < VS_LOCKS; ++k) {
        const struct vs_lock *l = &s->lock[s->current][k];
        if (l->step < VS_MAX_STEPS && l->track == t) locked |= (uint64_t)1 << l->step;
    }
    const int cw = 26, ch = 34;
    for (int i = 0; i < 16; ++i) {
        int st = ui.step_page * 16 + i, x = 6 + (i & 7) * 29, y = 72 + (i >> 3) * 58;
        if ((i & 3) == 0) { sint(n, st + 1, 1); vs_gfx_text(x, y + ch + 8, n, INK, 1); }
        if (st >= len) { vs_gfx_rect(x + cw / 2 - 2, y + ch / 2 - 2, 4, 4, INK); continue; }
        uint8_t v = p->steps[t][st];
        int end = 0, from = held_from(p, t, st, &end);
        if (v & VS_STEP_ON) {
            note_cell(x, y, t, v >> 4, p->ext[t][st] >> 5);
            int r = (int)((v >> 2) & 3u);
            for (int k = 0; k < r; ++k) vs_gfx_rect(x + 4, y + 6 + k * 6, cw - 8, 2, BG);          /* ratchets */
            if (locked >> st & 1u) vs_gfx_rect(x + 3, y + ch - 7, 4, 4, BG);                        /* locks */
            if (v & VS_STEP_ACCENT) vs_gfx_rect(x, y - 6, cw, 3, INK);
        } else if (from >= 0) {
            held_cell(x, y, t, p->steps[t][from] >> 4, p->ext[t][from] >> 5, (i & 7) == 0,
                      st == end || st == len - 1 || (i & 7) == 7 || (p->steps[t][st + 1] & VS_STEP_ON));
        } else frame2(x, y, cw, ch, INK);
        if (t != VS_DRONE_T && (p->ext[t][st] >> 5)) {                                              /* a bend: which way, and how far */
            const int bl = vs_bend_level(p->ext[t][st]) * 4;
            thick(x + 5, y + 16 + bl / 2, x + 20, y + 16 - bl / 2, (v & VS_STEP_ON) || from >= 0 ? BG : INK);
        }
        if (vs_running() && (int)pos == st) vs_gfx_rect(x + cw / 2 - 6, y + ch + 3, 13, 3, INK);   /* playhead */
    }
    if (ui.hold_key >= 0 && ui.hold_track == t) {                                                  /* the held step */
        const int x = 3 + (ui.hold_key & 7) * 29, y = 69 + (ui.hold_key >> 3) * 58;
        vs_gfx_frame(x, y, cw + 6, ch + 6, INK); vs_gfx_frame(x + 1, y + 1, cw + 4, ch + 4, INK);
    }
    if (vs_running()) { vs_gfx_text(4, 191, "KICK", INK, 1); duck_lane(34, 185, 200); }
    else her_words(6, 187, 10, 2, 37, INK, now);              /* she speaks when it is quiet */
    /* which 16 of the 64 */
    for (int pg = 0; pg < 4; ++pg) {
        int x = 6 + pg * 58, used = len - pg * 16;
        if (used < 0) used = 0;
        if (used > 16) used = 16;
        vs_gfx_frame(x, 211, 54, 7, INK);
        if (pg == ui.step_page) vs_gfx_rect(x, 211, 54, 7, INK);
        else if (used) vs_gfx_rect(x + 2, 213, used * 50 / 16, 3, INK);
    }
    knob_card(now);
    {   /* EDIT, ARP or a step held: what it does with the others */
        const char *l1 = 0, *l2 = 0;
        if (ui.prev_buttons >> VS_B_EDIT & 1u) { l1 = "EDIT +  SAVE: NEW  OCT-: CLEAR TRACK"; l2 = "SEQ: CLEAR ALL  OCT+: COPY  BLACK: MUTE"; }
        else if (ui.prev_buttons >> VS_B_ARP & 1u) { l1 = "ARP +  STEP: RATCHET"; l2 = "BLACK KEY: SOLO (AGAIN: UNSOLO)"; }
        else if (ui.hold_key >= 0) { l1 = "TAP OTHER STEPS: PASTE THIS ONE"; l2 = t == VS_DRONE_T ? "K4 NOTE  MAIN: LENGTH  BLACK: STACK" : "KNOBS LOCK  K4 NOTE  MAIN LEN  OCT BEND"; }
        if (l1) {
            vs_gfx_rect(0, 196, VS_W, 28, INK);
            vs_gfx_text_center(VS_W / 2, 200, l1, BG, 1);
            vs_gfx_text_center(VS_W / 2, 212, l2, BG, 1);
        }
    }
    const char *turned = ui.hold_key < 0 && ui.knob_focus < 4 && ui.knob_at && now - ui.knob_at < 2500u ? help_sound(t, quick_p(t, ui.knob_focus)) : 0;
    bottom(now, turned ? turned : ui.live ? "THE GRID FOLLOWS THE PLAYHEAD" : t == VS_DRONE_T ? "K1 DRV K2 CUT K3 REL K4 TUNE  HOLD EDIT" : "K1 DRV K2 CUT K3 DEC K4 TUNE  HOLD EDIT");
}

/* --- PUNCH: a lane of BLOOM, ENTOMB and DROWN under the pattern, one bar long --- */
static void draw_punch(uint32_t now)
{
    static const char *const names[3] = { "BLOOM", "ENTOMB", "DROWN" };
    struct vs_state *s = vs_state();
    unsigned lane = vs_lane_now(), at = lane >> 4;
    char b[28];
    scopy(b, "PAT ", sizeof b); snum(b, s->current + 1, 2, sizeof b); scat(b, "   PUNCH-IN LANE", sizeof b);
    top(b, now);
    for (int r = 0; r < 3; ++r) {
        int y = 24 + r * 64;
        chip(4, y, names[r], r == ui.punch_row, 2);
        for (int i = 0; i < 16; ++i) {
            int x = 5 + i * 14 + (i >> 2) * 2;
            if (s->punch[s->current][r * 2 + (i >> 3)] >> (i & 7) & 1u) vs_gfx_rect(x, y + 26, 12, 22, INK);
            else frame2(x, y + 26, 12, 22, INK);
            if (lane && (int)at == i) vs_gfx_rect(x, y + 51, 12, 3, INK);   /* the playhead */
        }
    }
    bottom(now, "PUNCH KEY: ROW  KEYS: STEPS");
}

/* The footer when there is nothing to tell: She Who Weeps's line,
 * crawling past like a ticker. */
static void bottom_her(uint32_t now)
{
    if (ui.live || ui.keys || ((int32_t)(ui.notice_until - now) > 0 && ui.notice[0])) { const char *h = knob_help(); bottom(now, h ? h : ui.keys ? "REC + PLAY: RECORD  LFO: ACCENT" : ""); return; }
    if (knob_help()) { bottom(now, knob_help()); return; }
    int speaking;
    const char *say = she_says(now, &speaking);
    if (say == her_talk(now)) { bottom(now, say); return; }      /* talking: each line stands still */
    char line[80]; int n = 0;
    for (const char *p = say; *p && n < 78; ++p) line[n++] = *p == '\n' ? ' ' : *p;
    line[n] = 0;
    vs_gfx_rect(0, 224, VS_W, 16, BG);
    vs_gfx_hline(0, 224, VS_W, INK);
    int w = vs_gfx_text_width(line, 1) + 60;
    int x = VS_W - (int)((now / 25u) % (unsigned)(w + VS_W));
    vs_gfx_text(x, 229, line, INK, 1);
}

static void oval(int cx, int cy, int rx, int ry, uint8_t c)
{
    for (int y = -ry; y <= ry; ++y) {
        int w = 0; while (w < rx && (w + 1) * (w + 1) * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) ++w;
        vs_gfx_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}
/* An eye shut: a lid in c, the crease and the lashes under it */
static void lid(int x, int y, int hw, int side, uint8_t c)
{
    for (int i = -hw; i <= hw; ++i) {
        const int d = y + 3 - i * i * 4 / (hw * hw) + side * i / 8;
        vs_gfx_rect(x + i, d - 3, 1, 2, c);
        vs_gfx_rect(x + i, d, 1, (i + 40) % 3 ? 2 : 5, !c);
    }
}
/* and open: a dark edge, the white of it in c, a ring and a pinprick */
static void eye(int x, int y, int hw, int hh, int look, uint8_t c)
{
    for (int e = 3; e >= 0; e -= 3)
        for (int i = 1 - hw - e; i < hw + e; ++i) { const int q = (hw + e) * (hw + e), k = (hh + e) * (q - i * i) / q; vs_gfx_rect(x + i, y - k, 1, 2 * k + 1, e ? !c : c); }
    const int r = hh > 5 ? 3 : hh - 1;
    oval(x + look, y, r, r, !c); vs_gfx_rect(x + look, y - 1, 1, 2, c);
}
/* Her eyes, at the right end of a red banner: shut and weeping. They open
 * when the kick lands, and while CUdGEL's character talks to her. */
static void banner_eyes(int x0, int y0, int y1, int shake, uint32_t now)
{
    for (int e = 0; e < 2; ++e) {
        const int x = x0 + 9 + e * 24 + (shake ? (int)(vs_gfx_rand() % 3u) - 1 : 0), y = y0 + 10, hears = listening(now);
        if (ducked() || hears) eye(x, y, 9, 5, hears ? -3 : 0, BG); else lid(x, y, 9, e * 2 - 1, INK);
        const int room = y1 - (y + 9), len = 3 + (int)((now / 70u + (unsigned)e * 5u) % 11u);
        vs_gfx_rect(x, y + 9, 2, len < room ? len : room, BG);
    }
}

/* --- the category pages: sound, FX and GLOBAL ---
 * One category at a time, named big; only its four parameters, one row per
 * knob (K1-K4 turn them directly); the row turned last is inverted. ENV (FX)
 * and OCT+ step to the next category, OCT- back. */

/* the page's band: its name, where it sits among the others as 4/9, and her eyes */
static void band(const char *group, int gi, int gn, int bw, int scale, uint32_t now)
{
    vs_gfx_rect(0, 18, bw, 30, INK);
    if (gn > 1) { char n[8]; sint(n, gi + 1, 1); scat(n, "/", sizeof n); snum(n, gn, 1, sizeof n); bold_right(bw - (bw < VS_W ? 52 : 54), 27, n, BG, 1); }
    vs_gfx_text_bold(6, scale == 3 ? 22 : 26, group, BG, scale);
    banner_eyes(bw - 48, 18, 48, 0, now); banner_rot(18, 48, bw);
}
static void category(const char *head, const char *group, int gi, int gn, const struct row *r, int icon, uint32_t now)
{
    top(head, now);
    int bw = icon >= 0 ? 184 : VS_W;                     /* the category, as a solid band */
    /* the name drops to the smaller size when it would reach the number */
    band(group, gi, gn, bw, vs_gfx_text_bold_width(group, 3) <= bw - (gn > 1 ? 88 : 60) ? 3 : 2, now);
    if (icon >= 0) icon_box(icon, r, now, 190, 18, 46, 30);
    vs_gfx_text(4, 52, gn > 1 ? (ui.view == VIEW_LFO ? "LFO/OCT: OTHER LFO" : "ENV/OCT: NEXT GROUP") : "", INK, 1);
    bold_right(VS_W - 4, 52, "K1-K4 TURN", INK, 1);
    for (int k = 0; k < 4; ++k) {
        int y = 63 + k * 40, on = ui.knob_focus == k;
        uint8_t fg = on ? BG : INK;
        if (on) vs_gfx_rect(0, y - 1, VS_W, 39, INK);
        else if (k) dotted(0, y - 2, VS_W);
        char kn[3] = { 'K', (char)('1' + k), 0 };
        vs_gfx_text(4, y + 5, kn, fg, 1);
        int nx = vs_gfx_text_bold(20, y + 2, r[k].name, fg, 2) + 6;
        if (r[k].locked) nx += chip(nx, y + 2, r[k].locked == 1 ? "LOCK" : "HELD", r[k].locked == 1, 1) + 4;
        int sc = vs_gfx_text_bold_width(r[k].value, 3) <= VS_W - 4 - nx ? 3 : 2;
        bold_right(VS_W - 4, y + (sc == 3 ? 0 : 2), r[k].value, fg, sc);
        bar(20, y + 27, VS_W - 24, 6, r[k].v, r[k].max, fg);
    }
    bottom_her(now);
}

/* --- the pages with a picture across them: the effects and LINK --- */
static void picture_page(const char *head, const char *group, int gi, int gn, const struct row *r, const char *foot, uint32_t now)
{
    top(head, now);
    band(group, gi, gn, VS_W, 3, now);
    for (int k = 0; k < 4; ++k) {
        int y = 122 + k * 25, on = ui.knob_focus == k;
        uint8_t c = on ? BG : INK;
        if (on) vs_gfx_rect(0, y - 1, VS_W, 24, INK); else if (k) dotted(0, y - 2, VS_W);
        char kn[3] = { 'K', (char)('1' + k), 0 };
        vs_gfx_text(4, y + 6, kn, c, 1);
        int nx = vs_gfx_text_bold(20, y + 3, r[k].name, c, 2) + 6;
        if (r[k].locked == 1) vs_gfx_text_bold(nx, y + 7, "LOCK", c, 1);
        bold_right(VS_W - 4, y + 3, r[k].value, c, 2);
        int w = VS_W - 24, f = r[k].max > 0 ? r[k].v * w / r[k].max : 0;
        vs_gfx_hline(20, y + 21, w, c); vs_gfx_rect(20, y + 20, f > w ? w : f, 3, c);
    }
    if (foot) bottom(now, foot); else bottom_her(now);
}
/* LEAD's TABLE and SCAN pages: the table's eight waves on the left, the first
 * at the bottom, and 16 steps on the right, each as high as the place in the
 * table it plays. The heavy wave is the one sounding now. */
#define TABLE_Y(pos) (110 - (int)(pos) * 49 / 127)
static void table_wave(int pos, int h, int heavy)
{
    int ly = 0, y0 = TABLE_Y(pos), x0 = 4 + pos * 14 / 127;
    for (int x = 0; x < 82; ++x) {
        int y = y0 - vs_wave_point((unsigned)pos, (unsigned)(x * 64 / 82)) * h / 90;
        if (heavy && x < 80) { const int yn = y0 - vs_wave_point((unsigned)pos, (unsigned)((x + 2) * 64 / 82)) * h / 90; vs_gfx_rect(x0 + x + 2, yn - 4, 1, 10, BG); }
        if (x) { if (heavy) { thick(x0 + x - 1, ly, x0 + x, y, INK); vs_gfx_line(x0 + x - 1, ly - 1, x0 + x, y - 1, INK); } else vs_gfx_line(x0 + x - 1, ly, x0 + x, y, INK); }
        ly = y;
    }
}
static void draw_table(void)
{
    const struct vs_state *s = vs_state();
    const uint8_t *st = s->pattern[s->current].steps[VS_LEAD_T];
    int run = vs_running(), len = track_len(VS_LEAD_T), at = (int)vs_track_position(VS_LEAD_T), pos = run || vs_track_activity(VS_LEAD_T) ? (int)vs_scan_now() : s->param[VS_LEAD_T][VS_SUB];
    for (int w = VS_WAVES - 1; w >= 0; --w) table_wave(w * 127 / (VS_WAVES - 1), 6, 0);
    table_wave(pos, 11, 1);
    for (int i = 0; i < 16; ++i) {
        int k = ui.step_page * 16 + i, x = 109 + i * 8 + (i >> 2), here = run && k == at;
        if (k >= len) break;
        int y = TABLE_Y(vs_scan_step(s->current, (unsigned)k)), own = vs_lock_get(s->current, (unsigned)k, VS_LEAD_T, VS_SUB) >= 0;
        if (here) { vs_gfx_rect(x, 116, 7, 3, INK); dotted(100, TABLE_Y(pos), x - 100); }
        if (st[k] & VS_STEP_ON) {                             /* a note: a block on a stem; its own place: hollow */
            vs_gfx_rect(x + 3, y, 1, 113 - y, INK); vs_gfx_rect(x, y - 3, 7, 6, INK);
            if (own) vs_gfx_rect(x + 2, y - 1, 3, 2, BG);
        } else vs_gfx_rect(x + 1, y - 1, 5, 1, INK);
        if (ui.hold_key >= 0 && ui.hold_step == k) vs_gfx_frame(x - 2, y - 5, 11, 10, INK);
    }
}
static void draw_sound(uint32_t now)
{
    struct vs_state *s = vs_state();
    const char *group = vs_sound_page((unsigned)ui.track, (unsigned)ui.sound_page);
    char head[24]; scopy(head, vs_track_name((unsigned)ui.track), sizeof head);
    scat(head, "  SYNTH", sizeof head);
    struct row r[4];
    for (int k = 0; k < 4; ++k) {
        int p = SOUND_P(k), val = s->param[ui.track][p];
        r[k].locked = 0;
        if (ui.hold_key >= 0 && ui.hold_track == ui.track) {
            int lv = vs_lock_get(s->current, (unsigned)ui.hold_step, (unsigned)ui.track, (unsigned)p);
            if (lv >= 0) { val = lv; r[k].locked = 1; } else r[k].locked = 2;   /* held: turning locks it */
        }
        r[k].name = vs_param_label((unsigned)ui.track, (unsigned)p);
        vs_value_format((unsigned)ui.track, (unsigned)p, val, r[k].value);
        r[k].v = val; r[k].max = 127;
    }
    if (ui.track == VS_LEAD_T && ui.sound_page < 2) {
        const char *h = knob_help();
        picture_page(head, group, ui.sound_page, N_SOUND, r, ui.hold_key >= 0 && !ui.sound_page ? "K3: THIS STEP'S OWN PLACE" : h ? h : "HOLD A STEP: SET ITS OWN PLACE", now);
        draw_table();
        return;
    }
    category(head, group, ui.sound_page, N_SOUND, r, ui.sound_page < 3 ? page_icon[ui.track][ui.sound_page] : rest_icon[ui.sound_page - 3], now);
}

static int bay(int x, int y) { static const uint8_t b[16] = { 0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5 }; return b[(y & 3) * 4 + (x & 3)]; }
/* The TANK: a vessel. Its level is the tail ringing in it now, DENSE its
 * thickness, WANDER its swell, DRIVE what tears its surface. */
static int tank_level(void) { int v = (int)vs_tank_view() * 340, q = 0; while ((q + 1) * (q + 1) <= v) ++q; return q > 255 ? 255 : q; }   /* quiet tails still show */
static void draw_tank(int x0, int y0, int w, int h, int level, uint32_t now)
{
    const uint8_t *mp = vs_state()->mparam;
    unsigned pf = vs_perf_now();
    int still = (pf & VS_PERF_ENTOMB) != 0, wob = still ? 0 : 10 + mp[VS_M_WANDER], drive = mp[VS_M_NODE] < 32 || still ? 0 : mp[VS_M_TDRIVE];
    vs_gfx_rect(x0, y0 - 4, 2, h + 4, INK); vs_gfx_rect(x0 + w - 2, y0 - 4, 2, h + 4, INK); vs_gfx_rect(x0, y0 + h - 2, w, 2, INK);
    vs_gfx_rect(x0 - 4, y0 - 4, 4, 2, INK); vs_gfx_rect(x0 + w, y0 - 4, 4, 2, INK);
    if (still) vs_gfx_rect(x0 - 4, y0 - 4, w + 8, 4, INK);                        /* the lid */
    int yb = y0 + h - 2, base = level * (h - 6) / 255, t = (int)(now / 14u);
    for (int x = x0 + 2; x < x0 + w - 2; ++x) {
        int s = (vs_gfx_isin(x * 3 + t) * wob + vs_gfx_isin(x * 7 - t * 2) * wob / 2) / 1400 * (base + 4) / (h / 2 + 4);
        if (drive > 30 && base > 2) { s += (int)(vs_gfx_rand() % 8u) * (drive - 30) / 130; if ((x + t) % 23 < 2) s += (drive - 30) / 9; }
        int ys = yb - base - s;
        ys = ys < y0 ? y0 : ys > yb ? yb : ys;
        for (int y = ys; y < yb; ++y) if (y < ys + 3 || 3 + mp[VS_M_DENSE] / 14 + (y - ys) * 16 / h > bay(x, y)) vs_gfx_pixel(x, y, INK);
    }
    if (base > 10) for (int l = 0; l < 8; ++l) {                                 /* its eight lines, ringing */
        int bx = x0 + 12 + l * (w - 28) / 7, up = still ? l * 5 % base : (int)((now / 26u + (unsigned)l * 37u) % (unsigned)base);
        if (up > base - 7) continue;
        vs_gfx_frame(bx - 1, yb - 8 - up, 7, 7, BG); vs_gfx_rect(bx + 1, yb - 6 - up, 3, 3, INK); vs_gfx_frame(bx, yb - 7 - up, 5, 5, BG);
    }
}
static void draw_fx(uint32_t now)
{
    struct vs_state *s = vs_state();
    struct row r[4];
    for (int k = 0; k < 4; ++k) {
        int p = ui.fx_page * 4 + k;
        r[k].name = vs_mparam_name((unsigned)p); vs_mparam_format((unsigned)p, r[k].value);
        r[k].v = s->mparam[p]; r[k].max = 127; r[k].locked = 0;
    }
    static const char *const foot[N_FX] = { "FX/OCT: NEXT GROUP", "BLACK 9 BLOOM  10 ENTOMB  11 DROWN", "CLEAN - GRIT - FOLD - RUST", 0, 0 };
    const char *f = foot[ui.fx_page];
    if (ui.fx_page == 3) f = vs_linked() ? "THE KICK COMES FROM CUdGEL" : s->mparam[VS_M_DKFROM] < 24 ? "ALONE: EVERY BEAT DUCKS" : "WAITS FOR THAT DRUM, OVER MIDI";
    if (knob_help()) f = knob_help();
    picture_page("FX", fx_pages[ui.fx_page], ui.fx_page, N_FX, r, f, now);
    const uint8_t *mp = s->mparam;
    if (ui.fx_page == 1 || ui.fx_page == 2) draw_tank(10, 58, 220, 58, tank_level() * (255 - (int)vs_duck_view() * mp[VS_M_DKTANK] / 200) / 255, now);
    else if (ui.fx_page == 0) {                              /* the three voices */
        for (int v = 0; v < 3; ++v)
            for (int x = 0, ly = 0; x < 224; ++x) {
                int y = 84 + v * (127 - mp[VS_M_CHWIDTH]) / 30 + (vs_gfx_isin(x * 2 + v * 85 + (int)(now * (unsigned)(mp[VS_M_CHRATE] + 8) / 1400u)) * mp[VS_M_CHDEPTH] / 5 + vs_gfx_isin(x * 5 + v * 40) * 4) / 127;
                if (x) { vs_gfx_line(7 + x, ly, 8 + x, y, INK); vs_gfx_line(7 + x, ly + 1, 8 + x, y + 1, INK); vs_gfx_line(7 + x, ly + 2, 8 + x, y + 2, INK); }
                ly = y;
            }
    } else if (ui.fx_page == 3) {                            /* four beats of it */
        static const uint8_t rel[VS_DK_RELS] = { 7, 14, 21, 28, 42, 56, 84, 112 };
        int len = rel[(mp[VS_M_DKREL] * VS_DK_RELS) >> 7];
        for (int x = 0; x < 224; ++x) {
            int e = x % 56 < len ? 100 - x % 56 * 100 / len : 0, y = 58 + e * e / 100 * mp[VS_M_DKDEPTH] / 127 * 50 / 100;
            for (int yy = y; yy < 114; ++yy) if (yy < y + 3 || bay(x, yy) < 7) vs_gfx_pixel(8 + x, yy, INK);
        }
        for (int k = 0; k < 4; ++k) vs_gfx_rect(8 + k * 56, 58, ducked() ? 9 : 5, 56, INK);
    } else {                                                 /* OUTPUT: how loud it is */
        int pk = (int)vs_output_peak() * 224 / 255;
        frame2(8, 66, 224, 40, INK);
        for (int x = 0; x < pk; ++x) for (int y = 70; y < 102; ++y) if (x < 150 || bay(x, y) < 26 - x / 10) vs_gfx_pixel(8 + x, y, INK);
    }
}
/* --- BEND (SEQ three times): each step's bend, and the pitch sliding between them --- */
static void draw_bend(uint32_t now)
{
    struct vs_state *s = vs_state();
    const struct vs_pattern *p = pat();
    const int t = ui.track, drone = t == VS_DRONE_T, range = s->bend[t][0];
    struct row r[4] = { { "BEND", "", (ui.brush + 3), 6, 0 }, { "RANGE", "", range, 24, 0 }, { "SLIDE", "", s->bend[t][1], 127, 0 }, { "TRACK", "", t, 2, 0 } };
    bend_text(r[0].value, t, ui.brush, sizeof r[0].value); bend_text(r[1].value, t, 3, sizeof r[1].value);
    sint(r[2].value, s->bend[t][1], 1); scopy(r[3].value, vs_track_name((unsigned)t), sizeof r[3].value);
    const char *h = knob_help();
    picture_page("PITCH BENDS", "BEND", 0, 1, r, h ? h : drone ? "HOLD OCT+ OR OCT- TO BEND IT" : "WHITE KEYS: BEND A STEP  HOLD OCT: PLAY", now);
    dotted(0, 85, VS_W);
    for (int i = 0; i < 16 && !drone; ++i) {
        const int k = ui.step_page * 16 + i, x = i * 15;
        if (k >= track_len(t)) break;
        const int y = 84 - vs_bend_level(p->ext[t][k]) * 10;
        vs_gfx_rect(x + 1, y < 84 ? y : 85, 13, y < 84 ? 85 - y : y - 84, INK);
        vs_gfx_rect(x + 1, y, 13, 3, INK);
        if (p->steps[t][k] & VS_STEP_ON) vs_gfx_rect(x + 5, 53, 5, 3, INK);                  /* the notes, along the top */
        if (vs_running() && (int)vs_track_position((unsigned)t) == k) vs_gfx_rect(x + 1, 116, 13, 3, INK);
    }
    const int y = 84 - vs_bend_now((unsigned)t) * 30 / (range << 8);                         /* the pitch now */
    if (y != 84) for (int x = 0; x < VS_W; x += 6) vs_gfx_rect(x, y < 52 ? 52 : y > 115 ? 115 : y, 3, 2, INK);
}
/* --- LINK (GLO twice): what it takes from CUdGEL --- */
static void draw_link(uint32_t now)
{
    struct vs_state *s = vs_state();
    int on = vs_linked();
    struct row r[4] = { { "CLOCK", "", 0, 1, 0 }, { "PATTERN", "", 0, 1, 0 }, { "DUCK", "", 0, 127, 0 }, { "PUNCH-IN", "", 0, 1, 0 } };
    static const uint8_t bit[4] = { VS_LINK_CLOCK, VS_LINK_PATTERN, 0, VS_LINK_MOVES };
    static const char *const yes[4] = { "CUdGEL", "FOLLOW", "", "SHARED" };
    for (int k = 0; k < 4; ++k) if (k != 2) { r[k].v = (s->link & bit[k]) != 0; scopy(r[k].value, r[k].v ? yes[k] : "OWN", sizeof r[k].value); }
    vs_mparam_format(VS_M_DKFROM, r[2].value); r[2].v = s->mparam[VS_M_DKFROM];
    int w = vs_clock_wobble(); char say[28] = "CLOCK WOBBLE, MS: ";
    if (w >= 0) sint(say + 18, w, 1);
    picture_page(on ? "LINK   CONNECTED" : "LINK   ALONE", on ? "LINKED" : "ALONE", 0, 1, r,
                 w >= 0 ? say : on ? "IT HEARS CUdGEL" : "ON CUdGEL: HOLD EDIT, PRESS GLO", now);
    vs_gfx_rect(12, 64, 78, 42, INK); vs_gfx_text_bold(21, 81, "CUdGEL", BG, 1); vs_gfx_rect(18, 70, 66, 2, BG);
    frame2(150, 64, 78, 42, INK); vs_gfx_text_bold(159, 81, "IKLwA", INK, 1);
    if (on) {
        vs_gfx_rect(90, 83, 60, 4, INK);
        for (int i = 0; i < 4; ++i) { int x = 92 + (int)((now / 12u + (unsigned)i * 14u) % 54u), big = ducked() && !i; vs_gfx_rect(x, big ? 74 : 80, 5, big ? 22 : 10, INK); }
    } else for (int x = 92; x < 148; x += 8) vs_gfx_rect(x, 84, 3, 2, INK);
}

static void draw_glo(uint32_t now)
{
    struct vs_state *s = vs_state();
    static const char *const n[4] = { "TEMPO", "SWING", "LENGTH", "PATTERN" };
    struct row r[4];
    for (int k = 0; k < 4; ++k) { r[k].name = n[k]; r[k].max = 127; r[k].locked = 0; }
    sint(r[0].value, s->mparam[VS_M_TEMPO], 1); r[0].v = s->mparam[VS_M_TEMPO] - 40; r[0].max = 210;
    vs_mparam_format(VS_M_SWING, r[1].value); r[1].v = s->mparam[VS_M_SWING];
    r[2].v = track_len(ui.track); sint(r[2].value, r[2].v, 1); r[2].max = 64;
    int pv = vs_pattern_pending() != 0xff ? (int)vs_pattern_pending() : s->current;
    sint(r[3].value, pv + 1, 2); r[3].v = pv; r[3].max = 15;
    if (vs_pattern_pending() != 0xff && ((now / 200) & 1)) scopy(r[3].value, "--", sizeof r[3].value);
    char hd[20] = "GLOBAL";                      /* the raw battery reading, for calibrating the icon */
    if (ui.bat16) { scopy(hd, "GLOBAL  BATT ", sizeof hd); snum(hd, ui.bat16 / 16, 1, sizeof hd); }
    category(hd, "GLOBAL", 0, 1, r, -2, now);
}

/* --- CORRUPT (SCL): the selected track, rotting a key at a time --- */
static void glitch_rows(int y0, int y1, int n, int amp)   /* slice and shove a few rows */
{
    for (int k = 0; k < n; ++k) {
        int y = y0 + (int)(vs_gfx_rand() % (unsigned)(y1 - y0)), h = 1 + (int)(vs_gfx_rand() % 4u);
        int dx = (int)(vs_gfx_rand() % (unsigned)(2 * amp + 1)) - amp;
        for (int r = y; r < y + h && r < y1; ++r) {
            /* in place, from the side it moves towards */
            for (int i = 0; i < VS_W; ++i) { const int x = dx > 0 ? VS_W - 1 - i : i, sx = x - dx; vs_gfx_pixel(x, r, (uint8_t)vs_gfx_get(sx < 0 ? 0 : sx >= VS_W ? VS_W - 1 : sx, r)); }
        }
    }
}
static void draw_corrupt(uint32_t now)
{
    struct vs_state *s = vs_state();
    const uint8_t *st = s->pattern[s->current].steps[ui.track];
    int len = track_len(ui.track), fresh = (int)(now - ui.cr_at) < 600 ? 600 - (int)(now - ui.cr_at) : 0;
    int live = ui.cr_key >= 0 && ui.cr_track == ui.track;
    top("CORRUPT", now);
    /* the title: black band, the word in red, static creeping in */
    vs_gfx_rect(0, 18, VS_W, 38, INK);
    vs_gfx_text_bold(8, 23, "CORRUPT", BG, 4);
    for (int i = 0; i < 40 + fresh / 4; ++i) vs_gfx_pixel((int)(vs_gfx_rand() % VS_W), 18 + (int)(vs_gfx_rand() % 38u), BG);
    banner_eyes(190, 20, 56, fresh, now);                    /* her eyes, shut to it */
    glitch_rows(18, 56, 1 + fresh / 100, 3 + fresh / 60);
    /* the track and how far gone it is */
    int rot = 0;
    for (int i = 0; i < len; ++i) if (live && st[i] != ui.cr_undo[i]) ++rot;
    char b[40], n[4];
    sint(n, ui.track + 1, 1); scopy(b, n, sizeof b); scat(b, " ", sizeof b); scat(b, vs_track_name((unsigned)ui.track), sizeof b);
    vs_gfx_text_bold(4, ui.track == VS_DRONE_T ? 64 : 60, b, INK, ui.track == VS_DRONE_T ? 2 : 3);
    /* what just happened, and what the next key does */
    if (live) {
        scopy(b, "KEY ", sizeof b); snum(b, ui.cr_key + 1, 1, sizeof b);
        scat(b, ": ", sizeof b); snum(b, rot, 1, sizeof b); scat(b, " STEPS", sizeof b);
        bold_right(VS_W - 4, 60, b, INK, 1);
        scopy(b, "KEY ", sizeof b); snum(b, ui.cr_key + 1, 1, sizeof b); scat(b, " AGAIN: UNDO", sizeof b);
        bold_right(VS_W - 4, 72, b, INK, 1);
    } else {
        bold_right(VS_W - 4, 60, "PRESS ANY", INK, 1);
        bold_right(VS_W - 4, 72, "WHITE KEY", INK, 1);
    }
    /* the steps: rotten ones in a checker, the playhead under */
    unsigned pos = vs_track_position((unsigned)ui.track);
    int page = (int)pos / 16 * 16;
    for (int i = 0; i < 16; ++i) {
        int x = 6 + (i & 7) * 29, y = 94 + (i >> 3) * 30, k = page + i;
        if (k >= len) { dotted(x, y + 10, 26); continue; }
        int hit = st[k] & VS_STEP_ON, bad = live && st[k] != ui.cr_undo[k];
        if (bad) {
            for (int yy = 0; yy < 22; ++yy) for (int xx = 0; xx < 26; ++xx)
                if (((xx >> 1) + (yy >> 1) + (int)(now / 90u)) & 1) vs_gfx_pixel(x + xx, y + yy, INK);
            if (hit) vs_gfx_rect(x + 7, y + 6, 12, 10, INK);
            else vs_gfx_rect(x + 7, y + 6, 12, 10, BG);
        } else if (hit) vs_gfx_rect(x, y, 26, 22, INK);
        else frame2(x, y, 26, 22, INK);
        if ((unsigned)k == pos && vs_running()) vs_gfx_rect(x, y + 24, 26, 3, INK);
    }
    /* the knobs */
    static const char *const nm[3] = { "TRACK", "STEPS", "MODE" };
    for (int r = 0; r < 3; ++r) {
        int y = 156 + r * 22, sel = ui.knob_focus == r;
        if (sel) vs_gfx_rect(0, y - 2, VS_W, 21, INK);
        uint8_t c = sel ? BG : INK;
        char kn[3] = { 'K', (char)('1' + r), 0 };
        vs_gfx_text(4, y + 4, kn, c, 1);
        vs_gfx_text_bold(20, y + 1, nm[r], c, 2);
        if (r == 0) scopy(b, vs_track_name((unsigned)ui.track), sizeof b);
        else if (r == 1) sint(b, ui.cr_amount, 1);
        else scopy(b, cr_modes[ui.cr_mode], sizeof b);
        bold_right(VS_W - 4, y + 1, b, c, 2);
        if (r == 1) for (int i = 0; i < 16; ++i)               /* AMOUNT as 16 teeth */
            vs_gfx_rect(110 + i * 5, y + (i < ui.cr_amount ? 3 : 11), 3, i < ui.cr_amount ? 12 : 4, c);
    }
    if (fresh) glitch_rows(56, 222, fresh / 50, fresh / 25);
    /* what the mode does, in plain words */
    static const char *const what[7] = { "ALL: A BIT OF EVERYTHING", "DRIFT: HITS SLIDE A STEP", "SLIP: NOTES SLIP UP/DOWN",
        "STUTTER: HITS ROLL 2-4X", "ERASE: HITS VANISH", "SPAWN: NEW HITS GROW", "ACCENT: ACCENTS FLIP" };
    bottom(now, what[ui.cr_mode % 7]);
}

/* --- KEYS (a tap of EDIT): the white keys play the track in key and scale --- */
static void draw_key(uint32_t now)
{
    static const char *const nn[13] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B", "--" };
    unsigned k = vs_key_step(0), sc = vs_scale_step(0);
    struct row r[4];
    char band[24];
    scopy(band, k < 12 ? nn[k] : "", sizeof band); if (k < 12) scat(band, " ", sizeof band);
    scat(band, vs_scale_name(sc), sizeof band);
    r[0].name = "KEY"; scopy(r[0].value, k < 12 ? nn[k] : "TUNE", sizeof r[0].value); r[0].v = (int)k; r[0].max = 12;
    r[1].name = "SCALE"; scopy(r[1].value, vs_scale_name(sc), sizeof r[1].value); r[1].v = (int)sc; r[1].max = 8;
    r[2].name = "OCTAVE"; vs_note_name((unsigned)ui.track, 0, r[2].value);
    r[2].v = vs_state()->param[ui.track][VS_TUNE]; r[2].max = 127;
    r[3].name = "TRACK"; scopy(r[3].value, vs_track_name((unsigned)ui.track), sizeof r[3].value); r[3].v = ui.track; r[3].max = 7;
    for (int i = 0; i < 4; ++i) r[i].locked = 0;
    char head[24]; scopy(head, "KEYS  ", sizeof head); scat(head, vs_track_name((unsigned)ui.track), sizeof head);
    category(head, band, 0, 1, r, -2, now);
    vs_gfx_rect(0, 51, VS_W, 10, BG);
    vs_gfx_text(4, 52, "WHITE KEYS PLAY  OCT: OCTAVE", INK, 1);
}

/* --- the grid's knob card: what K1-K4 just changed, big, for a moment --- */
static void knob_card(uint32_t now)
{
    if (!ui.knob_at || now - ui.knob_at > 1200u) return;
    struct vs_state *s = vs_state();
    int k = ui.knob_focus & 3, held = ui.hold_key >= 0;
    int t = held ? ui.hold_track : ui.track;
    char label[12], value[8]; int v = 0, max = 127;
    if (held && k == 3) {                                   /* K4 on a held step: its note */
        int note = pat()->steps[t][ui.hold_step] >> 4;
        unsigned e = pat()->ext[t][ui.hold_step], sh = e >> 5;
        scopy(label, t == VS_DRONE_T ? vs_shape_name(sh ? sh : (unsigned)(s->param[t][VS_WAVE] * VS_SHAPES) >> 7) : "NOTE", sizeof label);
        vs_note_name((unsigned)t, (unsigned)note, value); v = note; max = 15;
    } else {
        int p = quick_p(t, k), val = s->param[t][p];
        if (held) { int lv = vs_lock_get(s->current, (unsigned)ui.hold_step, (unsigned)t, (unsigned)p); if (lv >= 0) val = lv; }
        scopy(label, vs_param_label((unsigned)t, (unsigned)p), sizeof label);
        vs_value_format((unsigned)t, (unsigned)p, val, value); v = val;
    }
    int y0 = held ? 140 : 84, h = held ? 84 : 104;
    vs_gfx_rect(14, y0, 212, h, INK);
    vs_gfx_frame(18, y0 + 4, 204, h - 8, BG);
    char kl[16] = { 'K', (char)('1' + k), ' ', ' ', 0 };
    if (held) {
        char b[20], nb[4]; scopy(b, k == 3 ? "STEP " : "LOCK STEP ", sizeof b); sint(nb, ui.hold_step + 1, 2); scat(b, nb, sizeof b);
        vs_gfx_text_bold(26, y0 + 10, b, BG, 1);
        vs_gfx_text_bold(26, y0 + 24, label, BG, 2);
        bold_right(214, y0 + 20, value, BG, vs_gfx_text_bold_width(value, 4) < 100 ? 4 : 3);
    } else {
        scat(kl, label, sizeof kl);
        vs_gfx_text_bold(26, y0 + 10, kl, BG, 2);
        bold_right(214, y0 + 34, value, BG, vs_gfx_text_bold_width(value, 5) < 188 ? 5 : 3);
    }
    frame2(26, y0 + h - 26, 188, 10, BG);
    int f = v * 188 / max; if (f > 0) vs_gfx_rect(26, y0 + h - 26, f > 188 ? 188 : f, 10, BG);
}

/* --- MIXER (ARP tap): K1 picks, K2 sets. A spear each, standing as high as
 * the level: the sound fills the blade, the duck drives it into the ground (a
 * mark stays where it stood), a mute leaves only its outline. c on b: the
 * colors, swapped where K1 is. --- */
#define MIX_N 6                                  /* the tracks, then the chorus, the TANK and the main output */
#define MIX_W (VS_W / MIX_N)
#define MIX_Y 205                                /* the ground */
static const char *mix_name(int t)
{
    static const char *const nm[3] = { "CHOR", "TANK", "MAIN" };
    return t < VS_TRACKS ? vs_track_name((unsigned)t) : nm[t - VS_TRACKS];
}
static int mix_level(int t)
{
    static const uint8_t mp[3] = { VS_M_CHRET, VS_M_TRET, VS_M_OUT };
    return t < VS_TRACKS ? vs_state()->param[t][VS_LEVEL] : vs_state()->mparam[mp[t - VS_TRACKS]];
}
static void spear(int t, int x, int off, uint8_t c, uint8_t b, uint32_t now)
{
    enum { L = 50 };                             /* the blade */
    const struct vs_state *s = vs_state();
    const int duck = (int)vs_duck_view(), d = t < VS_TRACKS ? duck * s->param[t][VS_DUCK] / 127 : t == 4 ? duck * s->mparam[VS_M_DKTANK] / 127 : 0;
    const int cx = x + MIX_W / 2, y0 = MIX_Y - 58 - mix_level(t) * 80 / 127, y = y0 + d * 40 / 255;
    int a = 0;                                   /* what it sounds: the chorus is what the tracks send it */
    if (t < VS_TRACKS) a = (int)vs_track_activity((unsigned)t);
    else if (t == 4) a = tank_level();
    else if (t == 5) a = (int)vs_output_peak();
    else for (int i = 0; i < VS_TRACKS; ++i) a += (int)vs_track_activity((unsigned)i) * s->param[i][VS_CHO] / 127;
    if (a > 255) a = 255;
    const int fill = L - a * L / 255;
    for (int j = 0; j < L && y + j < MIX_Y; ++j) {
        const int hw = j < 34 ? j * (76 - j) / 145 : (L - j) * 9 / 16 + 1;
        if (off) { vs_gfx_pixel(cx - hw, y + j, c); vs_gfx_pixel(cx + hw, y + j, c); continue; }
        vs_gfx_hline(cx - hw, y + j, 2 * hw + 1, c);
        uint8_t *const p = &vs_fb[(y + j) * VS_STRIDE];    /* the empty part, straight into the row: c turned to b */
        if (j < fill) for (int i = 1 - hw, m = (j + 2) % 7; i < hw; ++i) {
            if (i > 0 ? m : (i + j) & 1) p[(cx + i) >> 3] ^= (uint8_t)(1u << ((cx + i) & 7));
            if (i > 0 && (m += 2) > 6) m -= 7;
        }
        vs_gfx_pixel(cx, y + j, j < fill ? c : b);
    }
    if (off) { for (int j = y + L; j < MIX_Y; j += 3) vs_gfx_pixel(cx, j, c); return; }
    if (d > 20) for (int j = 0; j < 14; ++j) { vs_gfx_pixel(cx - j / 2, y0 + j, c); vs_gfx_pixel(cx + j / 2, y0 + j, c); }
    for (int j = 0; y + L + j < MIX_Y; ++j) {    /* the shaft, bound under the blade */
        vs_gfx_hline(cx - 2, y + L + j, 5, c);
        if (j > 14) vs_gfx_pixel(cx, y + L + j, b); else if (j & 1) vs_gfx_hline(cx - 1, y + L + j, 3, b);
    }
    if (y + L < MIX_Y) vs_gfx_rect(cx - 4, y + L - 1, 9, 3, c);
    for (int i = -13; i <= 13; ++i) { const int h = (170 - i * i) / 34 + (i & 1); if (h > 0) vs_gfx_vline(cx + i, MIX_Y - h, h, c); }
    const int r = y + L + (int)((now / 14u + (uint32_t)t * 37u) % 90u);   /* a drop on its way down */
    if (a > 30 && r < MIX_Y - 6) vs_gfx_rect(cx + 4, r, 2, 4, c);
}
static void draw_mixer(uint32_t now)
{
    const struct vs_state *s = vs_state(); const int sel = ui.mix_cur; char b[8];
    top("MIXER  K1 PICK K2 SET", now);
    vs_gfx_rect(0, 18, VS_W, 30, INK);           /* no specks in this one: a still band is a faster screen */
    vs_gfx_text_bold(6, 22, mix_name(sel), BG, 3);
    if (sel < VS_TRACKS && (s->mute >> sel & 1)) vs_gfx_text_bold(112, 25, "MUTED", BG, 2);
    sint(b, mix_level(sel), 1); bold_right(VS_W - 6, 22, b, BG, 3);
    for (int t = 0; t < MIX_N; ++t) {
        const int x = t * MIX_W, on = t == sel, off = t < VS_TRACKS && (s->mute >> t & 1);
        if (on) vs_gfx_rect(x, 49, MIX_W, MIX_Y - 48, INK);
        spear(t, x, off, on ? BG : INK, on ? INK : BG, now);
        if (on) vs_gfx_rect(x, MIX_Y + 1, MIX_W, 18, INK);
        vs_gfx_text(x + (MIX_W + 1 - vs_gfx_text_width(mix_name(t), 1)) / 2, MIX_Y + 7, mix_name(t), on ? BG : INK, 1);
    }
    bottom_her(now);
}

/* --- LFO (a tap of LFO): the track's two LFOs, one at a time --- */
static void draw_lfo(uint32_t now)
{
    struct vs_state *s = vs_state();
    int t = ui.track, i = ui.lfo_page;
    const uint8_t *l = s->lfo[t][i];
    struct row r[4];
    r[0].name = "DEST";
    if (l[0]) scopy(r[0].value, vs_param_label((unsigned)t, l[0] - 1u), sizeof r[0].value);
    else scopy(r[0].value, "OFF", sizeof r[0].value);
    r[0].v = l[0]; r[0].max = VS_NPARAM;
    r[1].name = "RATE"; scopy(r[1].value, vs_lfo_rate_name(l[1]), sizeof r[1].value); r[1].v = l[1]; r[1].max = VS_LFO_RATES - 1;
    r[2].name = "DEPTH"; { int d = l[2] - 64; char n[6]; sint(n, d < 0 ? -d : d, 1);
        scopy(r[2].value, d > 0 ? "+" : (d < 0 ? "-" : ""), sizeof r[2].value); scat(r[2].value, n, sizeof r[2].value); }
    r[2].v = l[2]; r[2].max = 127;
    r[3].name = "SHAPE"; scopy(r[3].value, vs_lfo_shape_name(l[3]), sizeof r[3].value); r[3].v = l[3]; r[3].max = VS_LFO_SHAPES - 1;
    for (int k = 0; k < 4; ++k) r[k].locked = 0;
    char head[24]; scopy(head, "LFO  ", sizeof head); scat(head, vs_track_name((unsigned)t), sizeof head);
    category(head, i ? "LFO 2" : "LFO 1", i, 2, r, -2, now);
    /* where it is now: a dot riding the DEPTH bar's middle */
    int on = l[0] && l[2] != 64, x = 20 + (VS_W - 24) / 2 + vs_lfo_value((unsigned)t, (unsigned)i) * ((VS_W - 24) / 2 - 4) / 256;
    if (on) { uint8_t c = ui.knob_focus == 2 ? BG : INK; vs_gfx_rect(x - 2, 63 + 2 * 40 + 24, 5, 12, c); }
    if (!((int32_t)(ui.notice_until - now) > 0 && ui.notice[0]) && !ui.live && !ui.keys && !knob_help())
        bottom(now, "LFO/OCT: LFO 1-2  BLACK KEYS: TRACK");
}

/* --- FILES: one slot per row, the stock projects (S1 on) first --- */
static void draw_files(uint32_t now)
{
    struct vs_state *s = vs_state();
    static int file_top;
    if (!ui.slots_known) files_refresh();
    char head[20]; scopy(head, ui.bank ? vs_track_name(ui.bank - 1u) : "FILES  OCT: SOUNDS", sizeof head);
    if (ui.bank) scat(head, " SOUNDS", sizeof head);
    top(head, now);
    /* the name, the project's or the sound's, big: K3 moves the box, K4 changes the letter */
    vs_gfx_text_bold(4, 22, "NAME", INK, 1);
    for (int i = 0; i < VS_NAME_LEN; ++i) {
        int x = 38 + i * 16, on = i == ui.name_pos;
        char ch[2] = { file_name()[i], 0 };
        if (on) vs_gfx_rect(x - 1, 19, 15, 22, INK);
        else vs_gfx_hline(x, 40, 13, INK);
        vs_gfx_text_bold(x + 1, 22, ch[0] == ' ' ? (on ? "_" : "") : ch, on ? BG : INK, 2);
    }
    vs_gfx_hline(0, 46, VS_W, INK);
    const int rows = 5, rh = 29, ly = 49;
    const int stocks = FILE_STOCKS;
    if (file_top > FILE_ROWS - rows) file_top = FILE_ROWS - rows;
    if (ui.file_cur < file_top) file_top = ui.file_cur;
    if (ui.file_cur >= file_top + rows) file_top = ui.file_cur - rows + 1;
    for (int r = 0; r < rows; ++r) {
        int i = file_top + r, y = ly + r * rh, sel = i == ui.file_cur;
        uint8_t c = sel ? BG : INK;
        if (sel) vs_gfx_rect(0, y, VS_W, rh - 2, INK);
        char n[4]; sint(n, i < stocks ? i + 1 : i - stocks + 1, 2);
        if (i < stocks) n[0] = 'S';
        vs_gfx_text_bold(4, y + 6, n, c, 2);
        vs_gfx_text_bold(40, y + 6, ui.slot_used[i] ? ui.slot_name[i] : "- - -", c, 2);
        if (i == (ui.bank ? SND_AT(ui.bank - 1) - 1 : s->slot + stocks)) vs_gfx_rect(VS_W - 14, y + 10, 6, 6, c);
        if (!sel) dotted(0, y + rh - 2, VS_W);
    }
    static const char *const soft[4] = { "1 LOAD", "2 SAVE", "3 CLEAR", "4 NEW" };
    int x = 4;
    for (int k = 0; k < 4; ++k) {
        int armed = ui.confirm_key == k && (int32_t)(ui.confirm_until - now) > 0;
        x += chip(x, 200, k == 3 && ui.bank ? "4 BACK" : soft[k], armed && ((now / 150u) & 1u), 1) + 4;
    }
    bottom(now, "K1 SLOT  K3 MOVE  K4 LETTER  OCT LIST");
}

/* --- SONG (GLO three times) --- */
static void draw_song(uint32_t now)
{
    struct vs_state *s = vs_state();
    unsigned pe, pb; vs_song_status(&pe, &pb);
    top(s->song_on ? (s->song_stop ? "SONG   ON: STOPS" : "SONG   ON: LOOPS") : "SONG   OFF", now);
    const int rows = 6, rh = 30;
    int focus = ui.song_cur;
    if (focus < ui.song_top) ui.song_top = focus;
    if (focus >= ui.song_top + rows) ui.song_top = focus - rows + 1;
    int total = 0;
    for (int i = 0; i < s->song_len; ++i) total += s->song[i].bars;
    for (int r = 0; r < rows; ++r) {
        int i = ui.song_top + r, y = 19 + r * rh;
        if (i >= s->song_len) {
            if (i == 0) { vs_gfx_text_bold(4, y + 8, "EMPTY", INK, 3); vs_gfx_text(4, y + 40, "KEY 1 ADDS THIS PATTERN", INK, 1); }
            break;
        }
        const struct vs_song_step *e = &s->song[i];
        int cur = i == ui.song_cur, play = (unsigned)i == pe;
        uint8_t c = cur ? BG : INK;
        if (cur) vs_gfx_rect(0, y, VS_W, rh - 2, INK);
        char b[16], n[4];
        sint(n, i + 1, 2); vs_gfx_text_bold(4, y + 6, n, c, 2);
        if (i == ui.song_from) vs_gfx_rect(32, y + 6, 3, 16, c);                    /* PLAY starts here */
        scopy(b, "PAT ", sizeof b); snum(b, e->pattern + 1, 2, sizeof b);
        vs_gfx_text_bold(44, y + 6, b, c, 2);
        scopy(b, "X", sizeof b); snum(b, e->bars, 1, sizeof b);
        bold_right(VS_W - 4, y + 6, b, c, 2);
        if (play) vs_gfx_rect(44, y + 24, (int)(pb + 1) * (VS_W - 48) / e->bars, 2, c);   /* how far through */
        if (!cur) dotted(0, y + rh - 2, VS_W);
    }
    char b[32], n[8];
    int secs = total * 240 / (s->mparam[VS_M_TEMPO] ? s->mparam[VS_M_TEMPO] : 120);
    sint(n, s->song_len, 1); scopy(b, n, sizeof b); scat(b, s->song_len == 1 ? " ENTRY  " : " ENTRIES  ", sizeof b);
    snum(b, total, 1, sizeof b); scat(b, " BARS  ", sizeof b);
    snum(b, secs / 60, 1, sizeof b); scat(b, ":", sizeof b); snum(b, secs % 60, 2, sizeof b);
    vs_gfx_text_bold(4, 204, b, INK, 1);
    bottom(now, "1 ADD 2 DEL 3 ON/OFF 4 START");
}

/* --- HOME: She Who Weeps --- */
static const char *home_line(uint32_t now)
{
    if ((int32_t)(ui.seam_until - now) <= 0 && ui.knob_focus < 4 && ui.knob_at && now - ui.knob_at < 2500u)     /* the knob just turned, explained */
        return help_sound(ui.track, SOUND_P(ui.knob_focus));
    const char *talk = her_mood(now);
    if (!talk && !vs_running() && now - ui.stopped_at > 120000u) return "AWAITING DESCENT";
    return talk ? talk : her_lines[(now / 4500u * 7u) % (unsigned)N_LINES];
}

/* Her line, on one row, its letters twice as tall. While flip < 260 the letters spin before they
 * settle, like a departures board. */
static void words(const char *say, int y, int flip)
{
    char ln[41]; int n = 0;
    for (; say[n] && n < 40; ++n)
        ln[n] = say[n] <= ' ' ? ' ' : flip < 260 && (int)(vs_gfx_rand() % 260u) > flip ? (char)('A' + vs_gfx_rand() % 26u) : say[n];
    ln[n] = 0;
    vs_gfx_text_center(VS_W / 2, y, ln, BG, 1);
    for (int i = 16 * VS_STRIDE; i--;)                        /* each row of the band twice, from the last up */
        vs_fb[y * VS_STRIDE + i] = vs_fb[(y + i / VS_STRIDE / 2) * VS_STRIDE + i % VS_STRIDE];
}
enum { FLOOR = 139 };                                        /* on HOME she has the screen down to here */
/* One bit of a hair: bg pixels of black from x on, and in them w of ink from in on. All of her is made of these */
static void strand(int x, int y, int bg, int in, int w)
{
    if ((unsigned)y >= VS_H) return;
    const unsigned m = ((1u << bg) - 1u) << (x & 7), v = ((1u << w) - 1u) << in << (x & 7);
    for (int b = 0; b < 2; ++b) {
        const int c = (x >> 3) + b;
        if ((unsigned)c >= VS_STRIDE) continue;
        uint8_t *p = &vs_fb[y * VS_STRIDE + c];
        *p = (uint8_t)((*p & ~(m >> b * 8)) | v >> b * 8);
    }
}
/* The relief of her face: the right half (she is even), a sample every 4 pixels; 0 is outside it. Made by hand from soft bumps. */
static const uint8_t relief_of[22][9]={
{4,0,0,0,0,0,0,0,0},
{65,62,50,20,0,0,0,0,0},
{90,87,80,65,35,0,0,0,0},
{107,105,98,87,68,28,0,0,0},
{120,118,112,102,86,60,0,0,0},
{130,128,123,114,100,78,38,0,0},
{140,137,132,123,110,90,59,0,0},
{154,150,152,146,129,104,72,0,0},
{166,142,127,117,111,102,78,25,0},
{182,139,121,112,103,98,81,35,0},
{193,147,134,125,117,107,85,39,0},
{193,152,142,137,133,119,86,29,0},
{199,155,142,138,131,110,71,0,0},
{158,143,136,123,106,87,44,0,0},
{148,140,128,107,85,63,0,0,0},
{123,119,113,93,67,15,0,0,0},
{136,124,106,81,38,0,0,0,0},
{106,102,87,54,0,0,0,0,0},
{111,95,60,0,0,0,0,0,0},
{70,55,0,0,0,0,0,0,0},
{4,0,0,0,0,0,0,0,0},
{0}};
enum { FACE = 40 };                                          /* from its middle to the chin */
static int relief(int x, int y)                             /* 16 times finer; 0 outside */
{
    if (x < 0) x = -x;
    y += FACE;
    if (x > 31 || y < 0 || y > 2 * FACE) return 0;
    const uint8_t *p = &relief_of[y >> 2][x >> 2], *q = p + 9;
    if (!p[0] || !p[1] || !q[0]) return 0;
    x &= 3; y &= 3;
    return (p[0] * (4 - x) + p[1] * x) * (4 - y) + (q[0] * (4 - x) + q[1] * x) * y;
}
/* Her skin, in upright threads three pixels wide, thick where it faces the light (lx, ly; amb: from everywhere). Threads
 * from..9; it leans by slant, and the jaw reaches down to len */
static void skin(int cx, int hy, int lx, int ly, int amb, int slant, int len, int from)
{
    for (int k = from; k <= 10; ++k) for (int y = -FACE; y <= len; ++y) {
        const int s = y < 0 ? y : y * FACE / len, c = k * 3 + 1, a = relief(c + 3, s), b = relief(c - 3, s);
        const int l = amb - ((a && b ? a - b : c > 0 ? -900 : 900) * lx + (relief(c, s + 3) - relief(c, s - 3)) * ly) / 384;
        for (int i = 0; i < 3; ++i)
            if (l > (i == 1 ? 14 : i ? 78 : 46) && relief(c - 1 + i, s)) vs_gfx_pixel(cx + c - 1 + i - y * slant / 8, hy + y, INK);
    }
}
static void tear(int x, int y, int len, uint32_t now, int k, int w)
{
    const int pos = (int)((now / 40u + (unsigned)k * 17u) % (unsigned)len);
    vs_gfx_rect(x - 1, y, w + 2, len, BG); vs_gfx_rect(x, y, w, pos, INK); vs_gfx_rect(x - 1, y + pos, w + 2, 4, INK);
}
static void finger(int x0, int y, int x1, int dir, int droop)              /* long and jointed, hooked over the edge of the veil */
{
    const int n = (x1 - x0) * dir;
    for (int i = -2; i <= n; ++i) {
        const int left = n - i, k = (i > 10 && i < 15) || (i > 23 && i < 27), w = left < 3 ? 0 : left < 9 ? 1 : 2;
        const int x = x0 + i * dir, d = y + (i < 13 ? (13 - i) / 3 : (i - 13) * (i - 13) / droop);
        vs_gfx_rect(x, d - 4, 1, 9, BG);
        if (i >= 0) vs_gfx_rect(x, d - w - k, 1, 2 * w + 1 + k, INK);
        if (k && (i & 1)) vs_gfx_rect(x, d - 1, 1, 3, BG);
    }
}
/* Her face in the everyday: hair over all of it but a gap, and one eye in the gap that never shuts. The hair parts on the kick.
 * She looks aside while CUdGEL's character talks, and her mouth moves while she answers. */
static void her_face(int cx, int hy, uint32_t now)
{
    const int hears = listening(now), kick = ducked();
    const int gape = talk_turn(now) == TALK_HERS && now - ui.cue_at < 2200u ? (int)(now / 110u * 5u % 7u) : 0;
    /* lit from the right, from his side while he talks, from below on the kick */
    skin(cx, hy, kick ? 0 : hears ? -70 : 56, kick ? 70 : -30, 34, 0, FACE, kick ? -10 : 0);
    eye(cx + 11, hy - 5, 11, kick || hears ? 8 : 6, hears ? -4 : (int)(now / 1300u % 3u) - 1, INK);
    if (kick) eye(cx - 12, hy - 5, 9, 4, 1, INK);
    tear(cx + 11, hy + 7, 30, now, 1, 2);
    if (gape || kick) oval(cx, hy + 23, 5, 2 + gape + kick * 10, BG);
    for (int y = -45; y < 48; ++y) {
        const int g = 11 - y * y / 190, lo = kick ? -19 : 11 - g, hi = 11 + g + kick * 6;
        for (int l = -11; l <= 11; ++l) {
            const int x = l * 3 + vs_gfx_isin(y * 2 + l * 23) / 70, sh = y + l * l / 9;
            if ((x + 1 >= lo && x <= hi) || (y < -20 && x * x > 1100 - (y + 20) * (y + 20) * 3 / 2)) continue;
            strand(cx + x - 1, hy + y, 3, 1, (l & 1) || (sh > -34 && sh < -14) || sh > 28 ? sh > -30 && sh < -18 ? 2 : 1 : 0);
        }
    }
}
/* Her veil: forty-five threads falling from her head, with folds, and the light on its right. The TANK's tail makes it move. */
static void veil(int cx, int y1, int hy, uint32_t now)
{
    const int tide = 40 + (int)vs_tank_view(), t = (int)(now / 11u);
    for (int l = -22; l <= 22; ++l) {
        const int py = hy - 47 + l * l / 9;
        for (int y = py, w = 0; y < y1; ++y) {
            const int d = y - py, spread = l * (d < 40 ? d / 14 : 3 + (d - 40) / 9) / 4;
            const int sway = d > 50 ? vs_gfx_isin(d * 2 - t + l * 9) * (d - 50) / 1500 * tide / 128 : 0;
            if (!(d & 1)) { const int lit = 18 + vs_gfx_isin(l * 27 + d / 2 - t / 4) / 3 + l * 2; w = lit < 6 ? l & 1 : lit < 40 ? 1 : lit < 62 ? 2 : 3; }
            strand(cx + l * 3 + spread + sway, y, 0, 0, d < 3 ? 3 : w);
        }
    }
}
/* one eye, too close: the wet of it, veins, a ragged iris, and hair across it */
static void great_eye(int cx, int cy, uint32_t now)
{
    const int blink = (int)(now % 3700u), shut = blink < 120, up = shut ? -14 : 30 + (ducked() ? 5 : 0), lo = 20;
    const int look = vs_gfx_isin((int)(now / 23u)) / 10 + (int)(vs_gfx_rand() % 3u) - 1, ix = look, iy = -4;
    oval(cx, cy, 92, 62, BG);
    for (int x = -78; x <= 78; ++x) {
        const int k = 4900 - x * x, in = k > 0, t = x / 7;        /* the corners slope to the nose */
        const int a = (in ? -k * up / 4900 : 0) + t, b = (in ? k * lo / 4900 : 0) + t;
        for (int y = a + 3; in && y < b; ++y) {
            const int dx = x - ix, dy = y - iy, d = dx * dx + dy * dy, e = x < 0 ? x + 70 : 70 - x;
            int l = e / 3 + (y - a - 3) * 2 - (y > b - 5) * 7;     /* the white of it: dark in the corners and under the lid */
            if (d < 600) l = d > 500 || d < 90 ? 0 : 4 + (dy > 0 ? dy / 3 : 0) + (((dx * 5 / (dy ? dy : 1)) * 7 + (dy * 5 / (dx ? dx : 1)) * 3) & 7) * (d > 170 ? 1 : 2);
            if ((dx + 9) * (dx + 9) + (dy + 9) * (dy + 9) < 9) l = 16;
            if (l > bay(x + 80, y + 80)) vs_gfx_pixel(cx + x, cy + y, INK);
        }
        for (int c = 0; c < 5; ++c) {                            /* skin: folds over it, bags under it, thinning out */
            const int f = a - 5 - c * 5 - (in ? k * c / 1100 : 0), u = b + 4 + c * 6 + (in ? k * c / 1500 : 0), z = 78 - c * 7;
            if (x < -z || x > z) continue;
            vs_gfx_rect(cx + x, cy + f, 1, c ? 2 - (c > 2) : 4, INK);
            if (c < 4 && (c < 2 || x & 1)) vs_gfx_rect(cx + x, cy + u, 1, c ? 1 : 2, INK);
        }
    }
    for (int v = 0; v < 14; ++v) {                               /* veins, from the corners in, forking */
        const int d = v & 1 ? 1 : -1; int y = (v >> 1) * 4 - 13;
        for (int i = 0; i < 22 + v * 7 % 17; ++i) { y += (vs_gfx_isin(i * 19 + v * 77) > 70) - (vs_gfx_isin(i * 13 + v * 51) > 78); if (!shut) vs_gfx_pixel(cx + d * (60 - i), cy + y * (i + 20) / 40 + d * (60 - i) / 7, BG); }
    }
    for (int k = 0; k < 5; ++k) {                                /* it brims over */
        const int x = k * 21 - 44, y = cy + (4900 - x * x) * lo / 4900 + x / 7, n = 10 + (int)((now / 30u + (unsigned)k * 29u) % 60u);
        vs_gfx_rect(cx + x - 2, y, 6, n + 2, BG); vs_gfx_rect(cx + x, y - 1, 2, n, INK); vs_gfx_rect(cx + x - 1, y + n - 4, 4, 5, INK);
    }
    for (int k = 0; k < 9; ++k)                                  /* her hair, across it */
        for (int y = -66; y < 78; ++y) { const int x = cx - 84 + k * 9 + (k > 3) * 88 + (k > 3 ? -1 : 1) * (y + 66) * (k * 5 & 7) / 40 + vs_gfx_isin(y + k * 40) / 30; strand(x - 1, cy + y, 4, 1, 1 + (k & 1)); }
}
/* looking down the well: courses of stone, and at the bottom somebody looking up */
static void well(int cx, int cy, uint32_t now)
{
    static const uint8_t R[8] = { 66, 54, 45, 38, 32, 28, 25, 22 };
    oval(cx, cy, 68, 62, BG);
    for (int i = 0; i < 7; ++i)
        for (int a = 0; a < 512; ++a) {
            if ((a + i * 29 + (a * i >> 6)) % (54 - i * 2) < 5) continue;             /* the joints */
            const int s = (vs_gfx_isin(a / 2) + vs_gfx_isin((a + 1) / 2)) / 2, c = (vs_gfx_isin(a / 2 + 64) + vs_gfx_isin((a + 1) / 2 + 64)) / 2;
            const int rough = vs_gfx_isin(a * 5 + i * 50) / 70, lit = 15 - i * 2 + (s + c) / 26;   /* light from above her, less the deeper */
            for (int q = R[i + 1] + 2; q < R[i] + rough; ++q) {
                const int x = cx + c * q / 127, y = cy + i * i / 3 + s * q * 15 / 2032;
                if (lit > bay(x, y) || q > R[i] + rough - 2) vs_gfx_pixel(x, y, INK);
            }
        }
    const int y = cy + 13, up = (int)(now / 420u % 4u);          /* she is climbing */
    oval(cx, y - 1, 21, 20, BG);
    for (int e = -1; e <= 1; e += 2) {                            /* thin arms, a hand on the stone at each side */
        const int hx = cx + e * 34, hy = y - 13 - (up == (e > 0 ? 1 : 3)) * 5;
        for (int k = 0; k < 2; ++k) {                             /* black round it first */
            const int o = k ? 0 : 2; const uint8_t c = k ? INK : BG;
            for (int q = 0; q <= 16; ++q) {
                vs_gfx_rect(cx + e * (8 + q) - 1 - o, y + 15 - q / 2 - o, 3 + 2 * o, 3 + 2 * o, c);
                vs_gfx_rect(cx + e * (24 + q * 10 / 16) - 1 - o, y + 7 + (hy - y - 7) * q / 16 - o, 3 + 2 * o, 3 + 2 * o, c);
            }
            if (!k) oval(hx, hy - 6, 11, 9, BG);
            else for (int f = -2; f <= 2; ++f) for (int q = 0; q < 11 - f * f; ++q) vs_gfx_rect(hx + f * (3 + q / 5) , hy - q, 1 + (q < 3), 1, INK);
        }
    }
    oval(cx, y, 11, 15, BG); oval(cx, y, 8, 14, INK);
    for (int e = -1; e <= 1; e += 2) {
        oval(cx + e * 4, y - 3, 3, 5, BG);
        for (int l = 0; l < 3; ++l) vs_gfx_rect(cx + e * (11 + l * 3), y - 8 + l * 4, 1, 27 - l * 3, INK);
    }
    oval(cx, y + 8, 2, 5, BG);
}
/* the howl: her jaw far too low, her hair thrown out */
static void howl(int cx, int hy, uint32_t now)
{
    const int j = (int)(vs_gfx_rand() % 3u), my = hy + 27 + j;
    oval(cx, hy + 6, 40, 58, BG);
    skin(cx, hy, 34, -20, 74, 0, 63, -10);                            /* her face, pulled long */
    for (int e = -1; e <= 1; e += 2) {
        for (int i = -11; i <= 11; ++i) {                        /* eyes screwed up, falling away outwards */
            const int h = 8 - i * i / 17, y = hy - 9 + i / 2;
            if (h > 0) vs_gfx_rect(cx + e * (14 + i), y - h, 1, h * 2, BG);
            vs_gfx_rect(cx + e * (14 + i), y - h - 3, 1, 2, INK);
            if (i * i < 82) vs_gfx_rect(cx + e * (14 + i), y - i * i / 40, 1, 2, INK);
        }
        for (int k = 0; k < 3; ++k) vs_gfx_rect(cx + e * (3 + k * 2), hy - 28 + k * 2, 1, 12 - k * 2, BG);     /* the brow, knotted */
        tear(cx + e * 17, hy - 2, 46, now, e + 1, 2);
    }
    for (int y = -26; y <= 31; ++y) {                            /* the mouth, far too long */
        const int w = 15 - y * y / (y < 0 ? 58 : 84) + (vs_gfx_isin(y * 21) > 90);
        vs_gfx_rect(cx - w - 2, my + y, 2 * w + 5, 1, INK); vs_gfx_rect(cx - w, my + y, 2 * w + 1, 1, BG);
        if (y > -18 && y < 27) { vs_gfx_pixel(cx - 7 + (y + 18) * (45 - y - 18) / 160 + j / 2, my + y, INK); vs_gfx_pixel(cx + 6 - (y + 18) * (45 - y - 18) / 240, my + y, INK); }   /* strings of spit */
    }
    for (int k = -4; k <= 4; ++k) vs_gfx_rect(cx + k * 3 - 1, my - 25 + k * k / 2, 2, 6 - (k & 1), INK);
    for (int k = -8; k <= 8; ++k) if (k * k > 1) for (int y = -44; y < 70; ++y) {      /* the hair, thrown out from her */
        const int e = k < 0 ? -1 : 1, u = y + 44, x = cx + k * 3 + e * (13 + u * (66 - u / 3) * (10 + k * e) / 900) + vs_gfx_isin(u * 4 - (int)(now / 2u) + k * 45) * u / 1500;
        if (u < k * k / 8) continue;
        strand(x - 1, hy + y, 4, 1, 1 + (k & 1));
    }
}
static const uint32_t bird[21] = {               /* the bluebird, 32 across, the left one in the top bit; the beak is drawn apart, it moves */
    0x00003f00, 0x0000ffc0, 0x0001ffe0, 0x0003fce0, 0x0003fce0, 0x0003ffe0, 0x0007ffe0, 0x001fffe0, 0x007fffc0, 0x01dfffe0,
    0x03cfffe0, 0x07e7ffe0, 0x0ff1ffe0, 0x1bf83fc0, 0x31fe3fc0, 0x787eff80, 0xf81fff00, 0xf003fc00, 0xc0009000, 0x00009000,
    0x0001b000
};
static void bluebird(int x, int y, int say)                  /* two pixels to one; say: its beak open */
{
    for (int i = 0; i < 21; ++i)
        for (int k = 0; k < 32; ++k) if (bird[i] << k >> 31) vs_gfx_rect(x + k * 2, y + i * 2, 2, 2, INK);
    vs_gfx_rect(x + 54, y + 8 - say * 2, 6, 2, INK); vs_gfx_rect(x + 54, y + 10 + say * 2, 6 - say * 2, 2, INK);
}
/* she is over to the right, turned to what is on the left; look: how far her eyes do, 0 for shut */
static void aside(int hx, int hy, int look, uint32_t now)
{
    vs_gfx_clear(BG);
    veil(hx, FLOOR, hy, now);
    oval(hx, hy, 34, 44, BG);
    skin(hx, hy, -42, -14, 46, 1, FACE, -10);
    for (int e = -1; e <= 1; e += 2) if (look) eye(hx + e * 12, hy - 5 + e, 9, 5, look, INK); else lid(hx + e * 12, hy - 5 + e, 8, e, INK);
    for (int l = 0; l < 9; ++l) for (int y = -44; y < 50; ++y) {        /* the hair, tucked back on that side */
        const int x = hx + 7 + l * 4 - (y + 44) / 9 + (y < -10 ? 0 : (y + 10) / 4) + vs_gfx_isin(y * 2 + l * 23) / 60;
        if ((y < -20 && (x - hx) * (x - hx) > 1100 - (y + 20) * (y + 20) * 3 / 2) || x < hx + 20 - y * y / 100) continue;
        strand(x - 1, hy + y, 4, 1, 1 + (l & 1));
    }
}
/* she speaks to the bluebird, on her finger, and it answers. The bird is blue, the one thing here that is not red, */
static void sweetly(int cx, int hy, uint32_t now)
{
    const int turn = (int)(now / 1400u) & 1, say = (int)(now / 110u * 5u % 7u) / 2, hx = cx + 30, bx = cx - 92, by = hy - 22 + (turn && say > 1 ? -1 : 0);
    aside(hx, hy, 0, now);
    for (int i = -8; i <= 8; ++i) { const int x = hx + i - 3, y = hy + 22 - i * i / 11, g = turn || i * i > 30 ? 0 : say; vs_gfx_rect(x, y - 1, 1, 4 + g, INK); vs_gfx_rect(x, y, 1, 2 + g, BG); }   /* a small smile */
    oval(bx + 34, hy, 40, 34, BG);
    for (int k = 3; k >= 0; --k) finger(bx + 92 - k * 3, hy + 22 + k * 8, bx + (k ? 48 + k * 3 : 8), -1, k ? 44 : 900);
    bluebird(bx, by, turn && say > 1);
    vs_crt_state.x1 = bx + 64; vs_crt_state.y1 = by + 42;
}
/* and Vox's sigil: six strokes, each a bend through three points, and the ring. Its 612 by 312 becomes h tall */
static void sigil(int cx, int y0, int h)
{
    static const int16_t S[6][6] = {   /* from, the bend's handle, to: from the staff and its top */
        { 0, 0, 0, 306, 0, 612 }, { -49, 42, 0, 71, 49, 43 }, { -166, 142, -8, 210, 145, 158 }, { -166, 142, -41, 272, 115, 346 }, { -118, 304, 0, 246, 114, 304 }, { 115, 346, 24, 476, 0, 612 } };
    for (int i = 0; i < 6 * 129 + 128; ++i) {
        const int k = i / 129, t = i % 129, u = 128 - t; int x, y;
        if (k < 6) { const int16_t *s = S[k]; x = (s[0] * u * u + 2 * s[2] * u * t + s[4] * t * t) / 1024; y = (s[1] * u * u + 2 * s[3] * u * t + s[5] * t * t) / 1024; }
        else { x = -49 * 16 + vs_gfx_isin(t * 2 + 64) * 33 / 8; y = 380 * 16 + vs_gfx_isin(t * 2) * 29 / 8; }
        vs_gfx_rect(cx + (x * h + 4896 + 612 * 160) / 9792 - 10, y0 + (y * h + 4896) / 9792, 2, 2, INK);
    }
}
static void holding(int cx, int hy, uint32_t now)
{
    const int hx = cx + 38, sx = cx - 54, sy = 4 + vs_gfx_isin((int)(now / 9u)) / 60;
    aside(hx, hy, -3, now);
    vs_gfx_rect(0, 0, sx + 31, FLOOR, BG);
    sigil(sx, sy, 112);
    for (int i = -6; i <= 6; ++i) vs_gfx_rect(hx + i - 3, hy + 21 - i * i / 30, 1, 2, i * i < 30 ? BG : INK);
    vs_crt_state.x1 = sx + 30; vs_crt_state.y1 = 121;
    for (int k = 3; k >= 0; --k) for (int e = -1; e <= 1; e += 2) finger(sx + e * (62 - k * 3), 125 + k * 5, sx + e * (5 + k * 8), -e, 160);   /* two open hands under it */
}
/* Her other faces, as CUdGEL's character has his */
enum { SCREAM, CHORUS, EYE, WELL, HOWL, BIRD, SIGIL, FACES };
static void other_face(int form, int cx, int hy, uint32_t now)
{
    if (form == SCREAM) {                                     /* lit from inside, all hollows */
        skin(cx, hy, 0, 20, 120, 0, FACE, -10);
        for (int e = -1; e <= 1; e += 2) {
            oval(cx + e * 13, hy - 7, 9, 8, BG);
            vs_gfx_rect(cx + e * 13 - 1, hy, 3, 12 + (int)((now / 40u + (unsigned)(e + 1) * 9u) % 26u), BG);
        }
        oval(cx, hy + 22, 9, 15 + (int)(vs_gfx_rand() % 4u), BG);
    } else if (form == CHORUS)                                /* only her, three times */
        for (int e = -1; e <= 1; ++e) { oval(cx + e * 58, hy, 31, 43, BG); her_face(cx + e * 58, hy, now); }
    else if (form == EYE) great_eye(cx, hy + 6, now);
    else if (form == WELL) well(cx, hy + 10, now);
    else if (form == HOWL) howl(cx, hy, now);
    else if (form == BIRD) sweetly(cx, hy, now);
    else holding(cx, hy, now);
}
/* She Who Weeps, from y0 down to y1. She dips with the duck. */
static int weeper(int cx, int y0, int y1, uint32_t now)       /* returns where her face is */
{
    const int hy = y0 + 49 + (int)vs_duck_view() / 26;
    veil(cx, y1, hy, now);
    if (y1 == VS_H)                                           /* at boot, one fold is an iklwa: long blade, thin neck, shaft */
        for (int b = 0; b < 84; ++b) {
            const int d = b + 64, w = b < 50 ? (b < 32 ? b / 7 : (53 - b) / 5) : b > 55;
            const int x = cx + 1 + vs_gfx_isin(d * 2 - (int)(now / 11u)) * (d - 50) / 1500 * (40 + (int)vs_tank_view()) / 128, y = y0 + 32 + d;
            vs_gfx_hline(x - w - 2, y, w * 2 + 5, BG);
            vs_gfx_hline(x - w, y, w * 2 + 1, INK);
        }
    if (vs_state()->current != 12) { oval(cx, hy, 33, 43, BG); her_face(cx, hy, now); }   /* pattern 13: turned away */
    return hy;
}
/* --- On HOME the moves take the screen (every other page names them in its
 * header, top()): a red bar with one word, and each its own
 * weather. BLOOM: rings spreading. ENTOMB: the lid, everything still. DROWN:
 * the screen fills. DESCENT: it all runs downward. --- */
static void perf_overlay(uint32_t now)
{
    static uint32_t since; static unsigned was; static int water;
    unsigned pf = vs_perf_now();
    if (pf & ~was) since = now;
    was = pf;
    if (pf & VS_PERF_DROWN) water += (170 - water) / 6; else water -= (water + 5) / 6;
    if (pf & (VS_PERF_BLOOM | VS_PERF_WAIL))
        for (int r = 0; r < 7; ++r) {
            int rad = 10 + (int)((now / 14u + (unsigned)r * 22u) % 154u);
            for (int a = 0; a < 256; ++a) vs_gfx_rect(120 + vs_gfx_isin(a + 64) * rad / 127, 121 + vs_gfx_isin(a) * rad * 7 / 1270, 2 + rad / 60, 2, INK);
        }
    if (pf & VS_PERF_DESCENT) {
        int depth = (int)(now - since) / 25; if (depth > 34) depth = 34;
        for (int x = 0; x < VS_W; ++x) {
            int d = depth / 2 + (vs_gfx_isin(x * 5 + (int)(now / 20u)) * 9 + vs_gfx_isin(x * 17) * 6) * depth / 4300 + (int)(vs_gfx_rand() % 4u);
            if (d > 0) for (int y = 222; y > 18 + d; --y) vs_gfx_pixel(x, y, (uint8_t)vs_gfx_get(x, y - d));
        }
    }
    if (water > 2) {
        vs_crt_state.x1 = 0;
        int lv = 224 - water;
        for (int x = 0; x < VS_W; ++x) {
            int ys = lv + vs_gfx_isin(x * 3 + (int)(now / 12u)) * 7 / 127 + vs_gfx_isin(x * 7 - (int)(now / 7u)) * 4 / 127;
            for (int y = ys < 17 ? 17 : ys; y < 224; ++y) if (y < ys + 3 || (y - ys) / 5 + 3 > bay(x, y)) vs_gfx_pixel(x, y, INK);
        }
    }
    if (!pf) return;
    vs_crt_state.x1 = 0;                                     /* all red under a move */
    const char *word = pf & VS_PERF_WAIL ? "WAIL" : pf & VS_PERF_DESCENT ? "DESCENT" : pf & VS_PERF_DROWN ? "DROWN" : pf & VS_PERF_ENTOMB ? "ENTOMB" : "BLOOM";
    int y = (ui.view == VIEW_HOME ? 92 : 98) + (pf & VS_PERF_DESCENT ? vs_gfx_isin((int)(now / 6u)) * 3 / 127 : 0), tw = vs_gfx_text_bold_width(word, 4);
    vs_gfx_rect(0, y, VS_W, 46, INK);
    vs_gfx_rect(0, y + 2, VS_W, 1, BG); vs_gfx_rect(0, y + 43, VS_W, 1, BG);
    vs_gfx_text_bold((VS_W - tw) / 2, y + 7, word, BG, 4);
}

/* The tracks' filters side by side, the selected one solid. The curve is what
 * the knobs say; the upright line is where the cutoff is this moment. */
static void home_filters(void)
{
    for (int t = 0; t < VS_TRACKS; ++t) {
        const uint8_t *p = vs_state()->param[t];
        const int x0 = t * 81, sel = t == ui.track; const uint8_t c = sel ? BG : INK;
        int8_t o[64]; filter_pts(t, p[VS_CUT] / 2, p[VS_RES], p[VS_DUCKCUT], o);
        if (sel) vs_gfx_rect(x0, 163, 78, 44, INK); else vs_gfx_frame(x0, 163, 78, 44, INK);
        const int at = vs_track_activity((unsigned)t) > 2 ? 2 + (int)vs_cut_now((unsigned)t) * 73 / 127 : -9;
        for (int x = 2, ly = 0; x < 76; ++x) {
            const int y = 180 - o[(x - 2) * 63 / 73] * 14 / 100, d = x == 2 ? 0 : ly - y;
            vs_gfx_rect(x0 + x, d < 0 ? ly : y, 1, (d < 0 ? -d : d) + 2, c);
            for (int q = y + 3; q < 196; ++q) if ((x >= at && x < at + 2) || bay(x, q) < 4) vs_gfx_pixel(x0 + x, q, c);
            ly = y;
        }
        vs_gfx_text_center(x0 + 39, 198, vs_track_name((unsigned)t), c, 1);
    }
}

static void home_knobs(uint32_t now);
static void draw_home(uint32_t now)
{
    const uint8_t *mp = vs_state()->mparam;
    const int cx = VS_W / 2, hy = weeper(cx, 6, FLOOR, now);
    /* how hard the TANK is pushed, on its FX pages. It shows:
     * static in her face, the screen tearing, her other faces breaking through. */
    const int sink = mp[VS_M_SINK] - 64, over = mp[VS_M_REGEN] - 112, drive = mp[VS_M_NODE] < 32 ? 0 : mp[VS_M_TDRIVE] - 32;   /* 112: 100% */
    const int rage = (drive > 0 ? drive : 0) + (over > 0 ? over * 8 : 0) + 2 * (sink < 0 ? -sink : sink);
    int form = -1, edge = 0;
    if (vs_state()->current != 12) {
        for (int i = (int)vs_output_peak() / 6 + rage / 4; i > 0; --i) {
            const int x = (int)(vs_gfx_rand() % 37u) - 18, y = (int)(vs_gfx_rand() % 57u) - 28;
            if (x * x * 5 + y * y * 2 < 1600) vs_gfx_pixel(cx + x, hy + y, INK);
        }
        const uint32_t ph = now % 13000u;                    /* every 13 s one glitches in, holds three seconds, and glitches out */
        if (ph >= 9440u) {
            const int t = (int)(ph - 9440u);
            form = (int)((now / 13000u * 3u + 1u) % FACES);
            edge = t < 280 ? 280 - t : t > 3280 ? t - 3280 : 0;
            if (edge && (int)(vs_gfx_rand() % 280u) < edge) form = -1;
        }
        else if (rage > 40) {                                /* the TANK: they break through, each for most of a second */
            static uint32_t burst; static uint8_t which;
            if (ph < 8500u && now - burst >= 900u && (int)(vs_gfx_rand() % 2700u) < rage - 40) { burst = now; which = (uint8_t)(vs_gfx_rand() % FACES); }
            if (now - burst < 900u) { form = which; edge = rage / 2; }
        }
        if (ui.possessed) { form = SCREAM; edge = vs_gfx_rand() & 3u ? 0 : 200; }   /* DESCENT: the scream holds */
        if (form >= 0) other_face(form, cx, hy, now);
    }
    if (rage > 24) glitch_rows(0, FLOOR, rage / 24, rage / 12);
    if (edge || (form >= 0 && (vs_gfx_rand() & 3u) == 0)) {  /* tearing: slices thrown wide, a few blocks flipped */
        glitch_rows(0, FLOOR, 4 + edge / 20, 10 + edge / 6);
        for (int k = 0; k < 1 + edge / 70; ++k) {
            const int bx = (int)(vs_gfx_rand() % 200u), by = (int)(vs_gfx_rand() % 136u), bw = 12 + (int)(vs_gfx_rand() % 28u), bh = 2 + (int)(vs_gfx_rand() % 10u);
            for (int y = by; y < by + bh; ++y) for (int x = bx; x < bx + bw; ++x) vs_gfx_pixel(x, y, !vs_gfx_get(x, y));
        }
    }
    vs_crt_state.shake = vs_duck_view() > 220u || rage > 300 ? (int)(vs_gfx_rand() % 3u) - 1 : 0;
    perf_overlay(now);                                       /* over her, never over the knobs */
    home_knobs(now);
}
static void home_knobs(uint32_t now)
{
    vs_gfx_rect(0, FLOOR, VS_W, VS_H - FLOOR, BG);
    vs_gfx_rect(0, FLOOR + 2, VS_W, 20, INK);
    static const char *shown; static uint32_t shown_at;
    const char *say = home_line(now);
    if (say != shown) { shown = say; shown_at = now; }
    words(say, FLOOR + 5, now - shown_at < 260u ? (int)(now - shown_at) : 260);
    home_filters();
    /* the knobs: the track's FILTER page; the one turned last is inverted */
    for (int k = 0; k < 4; ++k) {
        const int x = k * 60, on = ui.knob_focus == k && now - ui.knob_at < 1500u; const uint8_t c = on ? BG : INK;
        char v[8], kn[3] = { 'K', (char)('1' + k), 0 };
        vs_param_format((unsigned)ui.track, (unsigned)(VS_CUT + k), v);
        if (on) vs_gfx_rect(x, 210, 59, 30, INK);
        vs_gfx_text(x + 3, 213, vs_param_label((unsigned)ui.track, (unsigned)(VS_CUT + k)), c, 1);
        vs_gfx_text(x + 3, 227, kn, c, 1);
        vs_gfx_text_bold(x + 19, 227, v, c, 1);
    }
}

/* --- Boot: she stands there, the name comes up through her, then both sink.
 * Then a bluebird drops onto a branch and says the words as they are typed,
 * as CUdGEL types its creed. They stay until BOOT_MS. --- */
static void draw_boot(uint32_t now)
{
    uint32_t t = now - ui.boot_start;
    vs_gfx_clear(BG);
    if (t > 6000u) {
        int y = 84, n = ((int)t - 6700) / 45, say = 0;        /* n: the letters typed so far */
        for (const char *p = "YOUR WELL,\0MAGIC MAKER,\0RUNS DEEP AND DARK.\0LOWER ME DOWN TO\0SHE WHO WEEPS,\0LAY ME STILL\0IN MY CRADLE.\0"; *p; ++p, y += 20)
            for (int x = VS_W / 2 + 1 - slen(p) * 6; *p; ++p, --n) {
                const char ch[2] = { *p, 0 };
                if (n > 0) x = vs_gfx_text(x, y, ch, INK, 2);
                if (n == 1) say = *p & 1;                    /* every vowel is odd: its beak opens on it */
            }
        vs_crt_state.x1 = VS_W; vs_crt_state.y1 = 65;
        y = t < 6400u ? 25 - (int)(6400u - t) / 5 : 25;
        bluebird(88, y, say);
        vs_gfx_rect(60, 65, 120, 2, INK);
        return;
    }
    weeper(VS_W / 2, 2, VS_H, now);
    if (t > 700u) {
        int w = vs_gfx_text_bold_width("IKLwA", 5), rise = t < 1500u ? (int)(1500u - t) / 9 : 0;
        vs_gfx_rect(0, 150 + rise, VS_W, 50, INK);
        vs_gfx_text_bold((VS_W - w) / 2, 155 + rise, "IKLwA", BG, 5);
        vs_gfx_rect(0, 206 + rise, VS_W, VS_H, BG);
#ifdef VS_FW_VERSION
        vs_gfx_text_center(VS_W / 2, 212 + rise, "BY VoXTECH  v" VS_FW_VERSION, INK, 1);
#else
        vs_gfx_text_center(VS_W / 2, 212 + rise, "BY VoXTECH", INK, 1);
#endif
        if (t > 2200u) vs_gfx_text_center(VS_W / 2, 226, vs_linked() ? "CUdGEL IS HERE" : "LISTENING FOR CUdGEL", INK, 1);
    }
    if (t > 3600u) {                                         /* going under */
        int lv = VS_H - (int)(t - 3600u) / 10;
        for (int x = 0; x < VS_W; ++x) {
            int y = lv + vs_gfx_isin(x * 3 + (int)(t / 9u)) * 6 / 127;
            vs_gfx_rect(x, y, 1, VS_H * 2, BG); vs_gfx_rect(x, y, 1, 3, INK);
        }
    }
}

void vs_ui_draw(uint32_t now)
{
    ++ui.frame;
    if (ui.boot_start == 0xffffffffu) ui.boot_start = now;
    vs_crt_state.invert = (int32_t)(ui.seam_until - now) > 0 && ((now / 90u) % 3u) != 0;
    vs_crt_state.shake = vs_crt_state.x1 = 0;
    int run = vs_running();
    if (ui.was_running && !run) ui.stopped_at = now;
    if (!ui.stopped_at) ui.stopped_at = now;
    ui.was_running = run;
    if (run) ui.ever_played = 1;
    hits_update(now);
    if (vs_link_cue_now() != ui.cue) { ui.cue = vs_link_cue_now(); ui.cue_at = now; }
    if (ui.view == VIEW_BOOT) { draw_boot(now); return; }
    /* a knob turning on HOME: every other frame is the shapes and knobs alone, so they follow the hand */
    if (ui.view == VIEW_HOME && (ui.frame & 1u) && now - ui.knob_at < 400u) { home_knobs(now); return; }
    vs_gfx_clear(BG);
    switch (ui.view) {
    case VIEW_SEQ: draw_seq(now); break;
    case VIEW_SOUND: draw_sound(now); break;
    case VIEW_FX: draw_fx(now); break;
    case VIEW_FILE: draw_files(now); break;
    case VIEW_CORRUPT: draw_corrupt(now); break;
    case VIEW_MIX: draw_mixer(now); break;
    case VIEW_LFO: draw_lfo(now); break;
    case VIEW_SONG: draw_song(now); break;
    case VIEW_HOME: draw_home(now); break;
    case VIEW_KEY: draw_key(now); break;
    case VIEW_LINK: draw_link(now); break;
    case VIEW_PUNCH: draw_punch(now); break;
    case VIEW_BEND: draw_bend(now); break;
    default: draw_glo(now); break;
    }
}
