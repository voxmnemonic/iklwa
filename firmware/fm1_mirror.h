/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * The mirror: this FM-1's screen on a computer, as MIDI SysEx over USB. The
 * same messages as CUdGEL's (its firmware/fm1_mirror.h describes them and its
 * web/mirror.html shows them), with 'I' for IKLwA and red as the only color:
 *   F0 7D 'V' 'M' 'I' band pos_lo pos_hi token... F7
 * It sends only while asked: CC 109 on channel 10, 2 to start over with a whole
 * screen, 1 to go on, 0 to stop, and it stops after three seconds without one.
 * All of it is in the control loop and only into free room in the USB queue. */
#ifndef FM1_MIRROR_H
#define FM1_MIRROR_H

#define MR_BYTES 128u
#define MR_ROWS 8u                                      /* of a message's band: half of one of ours */
_Static_assert(BAND_ROWS == 2u * MR_ROWS, "two of its bands to one of ours");
static struct { uint8_t on, band, busy, torn; uint16_t pos; uint32_t heard, hash, sent[N_BANDS]; } mr;

/* One message from mr.pos on, which moves on once it is sent. 0: nothing to send, or no room */
static int mr_send(void)
{
    if (!mr.on) return 0;
    if (!mr.busy) {                                     /* the next band that changed, in turn */
        unsigned i = 0;
        for (; mr.sent[mr.band] == band_now[mr.band]; mr.band = (uint8_t)((mr.band + 1u) % N_BANDS)) if (++i > N_BANDS) return 0;
        mr.busy = 1; mr.torn = 0; mr.pos = 0; mr.hash = band_now[mr.band];
    }
    if (mr.hash != band_now[mr.band]) mr.torn = 1;      /* it changed half way: finish, then send it again */
    const unsigned at = mr.pos % (MR_ROWS * VS_W), half = mr.pos / (MR_ROWS * VS_W);
    uint8_t d[VS_W], m[MR_BYTES] = { 0xf0, 0x7d, 'V', 'M', 'I', (uint8_t)(mr.band * 2u + half), at & 127u, (uint8_t)(at >> 7) };
    unsigned n = 8, r = at / VS_W, x = at % VS_W;
    for (; r < MR_ROWS; ++r, x = 0) {
        vs_gfx_row_diff((int)(mr.band * BAND_ROWS + half * MR_ROWS + r), (int)r, d);
        while (x < VS_W) {                              /* tokens stay inside a row */
            if (n >= MR_BYTES - 1u) goto full;
            unsigned run = 1, bits = 0, c = d[x] ? 0x60u : 0x40u;
            while (run < 120u && x + run < VS_W && d[x + run] == d[x]) ++run;
            if (run < 6u && x + 6u <= VS_W) { for (run = 0; run < 6u; ++run) bits = bits << 1 | d[x + run]; c = bits; }
            else if (run >= 40u) { run /= 20u; c += run + 18u; run *= 20u; }
            else { if (run > 20u) run = 20u; c += run - 1u; }
            m[n++] = (uint8_t)c; x += run;
        }
    }
full:
    m[n++] = 0xf7;
    if (fm1_midi_send_port(FM1_MIDI_USB, m, n)) return 0;
    mr.pos = (uint16_t)((half * MR_ROWS + r) * VS_W + x);
    if (mr.pos < BAND_ROWS * VS_W) return 1;
    mr.sent[mr.band] = mr.torn ? ~band_now[mr.band] : mr.hash;
    mr.busy = 0;
    mr.band = (uint8_t)((mr.band + 1u) % N_BANDS);
    return 1;
}
static void mr_task(uint32_t now)
{
    const unsigned ask = mr_ask;
    if (ask) {
        mr_ask = 0;
        mr.heard = now;
        if (ask != 2u || !mr.on) {                      /* start over: every band */
            mr.on = ask != 1u; mr.busy = 0;
            for (unsigned b = 0; b < N_BANDS; ++b) mr.sent[b] = ~band_now[b];
        }
    }
    if (now - mr.heard > 3000u) mr.on = 0;
    /* a few pieces, about 2 ms: the knobs are waiting */
    const uint32_t from = fm1_millis();
    while (fm1_millis() - from < 2u && mr_send()) {}
}
#endif
