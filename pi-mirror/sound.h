/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * The FM-1s' sound. Each is a USB sound card too (stereo, 24 bits, 44.1 kHz, after its volume knob). Here they are
 * mixed for the TV, the Pi 3's headphone jack and a USB sound adapter, and recorded, a file for each FM-1, to a USB stick.
 *
 * Every box and every output has a clock of its own. For playing live the way is short: an output asks for what it needs
 * every millisecond, and that is resampled straight from what each box has just sent. How much is kept in hand starts small
 * and grows where it turns out too little. The recorder goes by the Pi's own clock at 48 kHz, so its two files stay in step.
 * Three threads: `sound_thread` moves the sound and never waits, `keeper_thread` opens and closes the devices,
 * `rec_thread` writes the files. */
#include <stdatomic.h>
#include <math.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#define FS 48000
/* ---- from one clock to another ---- */
#ifndef TAPS                                      /* fewer for an emulated Pi, which is slow at this */
#define TAPS 64
#endif
#define PHASES 512
#define RING (1 << 15)                            /* frames */
struct ring { float f[RING][2]; uint64_t w; unsigned gen; };       /* what a box sent; how much; which time it was plugged in */
struct rs {                                       /* one reader of a ring */
    double r, step, rate, slow, trim;             /* where it is; frames per frame out; frames a second out; the slow error, what it adds up to */
    int target, most, on, fade; unsigned dry, gen; double age;    /* frames kept in hand, and too many; times it ran dry; seconds since it started */
};
static float kernel[PHASES + 1][TAPS];
static void kernel_make(void)
{
    for (int pass = 0; pass <= PHASES; ++pass) {
        double sum = 0;
        for (int k = 0; k < TAPS; ++k) {
            const double x = k - (TAPS / 2 - 1) - (double)pass / PHASES, u = x / (TAPS / 2), px = 3.14159265358979 * x;
            double i0 = 0, term = 1; const double q = u * u < 1 ? 8 * sqrt(1 - u * u) / 2 : 0;       /* Kaiser, 8 */
            for (int m = 1; m < 40; ++m) { i0 += term; term *= q * q / (m * m); }
            sum += kernel[pass][k] = (float)((fabs(x) < 1e-9 ? 1 : sin(px) / px) * i0);
        }
        for (int k = 0; k < TAPS; ++k) kernel[pass][k] /= (float)sum;
    }
}
static void rs_start(struct rs *s, double from, double to, int target, int most) { memset(s, 0, sizeof *s); s->step = from / to; s->rate = to; s->target = target; s->most = most; }
static void ring_push(struct ring *q, const float (*in)[2], int n)
{
    for (int i = 0; i < n; ++i, ++q->w) { q->f[q->w & (RING - 1)][0] = in[i][0]; q->f[q->w & (RING - 1)][1] = in[i][1]; }
}
/* n frames out, each `step` further on. How much is in hand steers the step, slowly enough not to be heard */
static void rs_pull(const struct ring *q, struct rs *s, float (*out)[2], int n)
{
    int i = 0;
    double fill = (double)q->w - s->r;
    if (s->on && fill > s->target + s->most) s->on = 0;                    /* a long wait somewhere: start over */
    if (!s->on && q->w >= (uint64_t)s->target + TAPS) { s->r = (double)q->w - s->target; fill = s->target; s->on = 1; s->slow = 0; s->fade = 0; s->age = 0; }
    if (s->on) {
        const double dt = n / s->rate, rate = s->step * s->rate;
        const double g = s->age < 15 ? .4 : .1;                       /* find the other clock, then hold it gently */
        s->age += dt;
        s->slow += (fill - s->target - s->slow) * dt * g / .4;
        s->trim += s->slow * g * g / 4 / rate * dt;
        s->trim = s->trim > .005 ? .005 : s->trim < -.005 ? -.005 : s->trim;
        double by = s->trim + s->slow * g / rate;
        by = s->step * (1 + (by > .006 ? .006 : by < -.006 ? -.006 : by));
        for (; i < n; ++i, s->r += by) {
            const uint64_t at = (uint64_t)s->r;
            if (at + TAPS / 2 >= q->w) { s->on = 0; ++s->dry; break; }
            const float ph = (float)(s->r - (double)at) * PHASES; const int p = ph < PHASES ? (int)ph : PHASES - 1; const float f = ph - (float)p;
            const float *a = kernel[p], *b = kernel[p + 1];
            float l = 0, r = 0, x[TAPS][2];
            const unsigned from = (unsigned)(at - (TAPS / 2 - 1)) & (RING - 1);
            const float (*src)[2] = q->f + from;
            if (from > RING - TAPS) { for (int k = 0; k < TAPS; ++k) memcpy(x[k], q->f[(from + (unsigned)k) & (RING - 1)], sizeof x[k]); src = (const float (*)[2])x; }
            for (int k = 0; k < TAPS; ++k) { const float c = a[k] + (b[k] - a[k]) * f; l += src[k][0] * c; r += src[k][1] * c; }
            if (s->fade < 256) { const float g = (float)++s->fade / 256; l *= g; r *= g; }
            out[i][0] = l; out[i][1] = r;
        }
    }
    if (i < n) memset(out + i, 0, (size_t)(n - i) * sizeof *out);
}

/* ---- the kernel's sound devices, without alsa-lib ---- */
enum { P_FREE, P_READY, P_DEAD };                 /* keeper: FREE to READY, DEAD to FREE. The sound thread: READY to DEAD */
enum { O_USB, O_HDMI, O_JACK };
struct pcm {
    _Atomic int st, stop;
    int fd, card, capture, kind, out, hello, fmt, rate, room, lead, lane, going; unsigned xruns, block;   /* lead: frames kept ready in it; block: of 192, HDMI's */
    int64_t since; uint64_t sent;
    float peak;                                   /* the loudest that came in, for the log */
    struct ring in; struct rs rec;                /* a box's: what came, and the recorder's reader */
    struct rs from[8];                            /* an output's: its readers of the boxes */
};
static struct pcm pcms[8];
static _Atomic int card_kind[32];                 /* cards with a box: 1, or its kind once it has said it */
static _Atomic int hdmi_on;                       /* counts up whenever the TV picture starts */

static struct snd_mask *hw_mask(struct snd_pcm_hw_params *p, int i) { return &p->masks[i - SNDRV_PCM_HW_PARAM_FIRST_MASK]; }
static struct snd_interval *hw_iv(struct snd_pcm_hw_params *p, int i) { return &p->intervals[i - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL]; }
static int pcm_setup(struct pcm *p, int fmt, int rate)
{
    struct snd_pcm_hw_params h;
    memset(&h, 0, sizeof h);
    for (int i = 0; i < COUNT(h.masks); ++i) memset(&h.masks[i], 0xff, sizeof h.masks[i]);
    for (int i = 0; i < COUNT(h.intervals); ++i) h.intervals[i].max = ~0u;
    h.rmask = h.info = ~0u;
    memset(hw_mask(&h, SNDRV_PCM_HW_PARAM_ACCESS), 0, sizeof(struct snd_mask)); hw_mask(&h, SNDRV_PCM_HW_PARAM_ACCESS)->bits[0] = 1u << SNDRV_PCM_ACCESS_RW_INTERLEAVED;
    memset(hw_mask(&h, SNDRV_PCM_HW_PARAM_FORMAT), 0, sizeof(struct snd_mask)); hw_mask(&h, SNDRV_PCM_HW_PARAM_FORMAT)->bits[fmt / 32] = 1u << fmt % 32;
    struct snd_interval *v = hw_iv(&h, SNDRV_PCM_HW_PARAM_CHANNELS); v->min = v->max = 2; v->integer = 1;
    v = hw_iv(&h, SNDRV_PCM_HW_PARAM_RATE); v->min = v->max = (unsigned)rate; v->integer = 1;
    hw_iv(&h, SNDRV_PCM_HW_PARAM_PERIOD_SIZE)->min = (unsigned)rate / (p->out == O_USB ? 1000 : 200);     /* the kernel takes the smallest from here */
    hw_iv(&h, SNDRV_PCM_HW_PARAM_BUFFER_SIZE)->max = (unsigned)rate / 2;            /* and the biggest up to here */
    if (ioctl(p->fd, SNDRV_PCM_IOCTL_HW_PARAMS, &h)) return -1;
    p->fmt = fmt; p->rate = rate; p->room = (int)hw_iv(&h, SNDRV_PCM_HW_PARAM_BUFFER_SIZE)->min;
    struct snd_pcm_sw_params s = { .proto = SNDRV_PCM_VERSION, .period_step = 1, .avail_min = 1, .start_threshold = 0x7fffffff, .stop_threshold = (unsigned)p->room };
    if (ioctl(p->fd, SNDRV_PCM_IOCTL_SW_PARAMS, &s)) return -1;
    say("sound card %d: %s, %d Hz, format %d, %u at a time, room for %d", p->card, p->capture ? "in" : "out", rate, fmt, hw_iv(&h, SNDRV_PCM_HW_PARAM_PERIOD_SIZE)->min, p->room);
    return 0;
}
/* Switches on, volumes at 0 dB: many adapters start quiet. A microphone's way through to the output goes off.
 * A box's volume goes all the way up instead: its range is 0 to 127, which USB takes for 0 to 0.5 dB, and there 0 is silence */
static void mixer_set(int fd, int box)
{
    static struct snd_ctl_elem_id id[256];
    struct snd_ctl_elem_list l = { .space = COUNT(id), .pids = id };
    if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_LIST, &l)) return;
    for (unsigned i = 0; i < l.used; ++i) {
        const char *name = (const char *)id[i].name;
        const int sw = strstr(name, " Switch") != 0, side = strstr(name, "Playback") && !strncmp(name, "Mic", 3);
        if (box && !strstr(name, "Capture")) continue;
        if (id[i].iface != SNDRV_CTL_ELEM_IFACE_MIXER || (!sw && !strstr(name, " Volume"))) continue;
        struct snd_ctl_elem_info in = { .id = id[i] };
        if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_INFO, &in) || !(in.access & SNDRV_CTL_ELEM_ACCESS_WRITE)) continue;
        if (in.type != SNDRV_CTL_ELEM_TYPE_BOOLEAN && in.type != SNDRV_CTL_ELEM_TYPE_INTEGER) continue;
        long v = sw ? !side : side ? in.value.integer.min : in.value.integer.max;
        union { struct snd_ctl_tlv t; unsigned w[2 + 64]; } db = { .t = { .numid = in.id.numid, .length = 64 * 4 } };
        const int *d = (const int *)db.t.tlv;
        if (!sw && !side && !box && in.access & SNDRV_CTL_ELEM_ACCESS_TLV_READ && !ioctl(fd, SNDRV_CTL_IOCTL_TLV_READ, &db)) {
            const long lo = in.value.integer.min, hi = in.value.integer.max; long at = v;
            if (d[0] == 1 && (d[3] & 0xffff)) at = lo - d[2] / (d[3] & 0xffff);
            else if ((d[0] == 4 || d[0] == 5) && d[3] > d[2]) at = lo + (long)((double)-d[2] * (double)(hi - lo) / (d[3] - d[2]) + .5);
            v = at < lo ? lo : at > hi ? hi : at;
        }
        struct snd_ctl_elem_value e = { .id = in.id };
        for (unsigned k = 0; k < in.count && k < 8; ++k) e.value.integer.value[k] = v;
        const int r = ioctl(fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &e);
        say("   %s = %ld%s", name, v, r < 0 ? ": refused" : "");
    }
}
static void pcm_dead(struct pcm *p, const char *why) { say("sound card %d stopped: %s", p->card, why); p->lane = -1; atomic_store(&p->st, P_DEAD); }
static int pcm_go(struct pcm *p)                  /* start, or start again after a gap */
{
    if (ioctl(p->fd, SNDRV_PCM_IOCTL_PREPARE)) return -1;
    p->going = 0; p->block = 0;
    if (p->capture) { return ioctl(p->fd, SNDRV_PCM_IOCTL_START); }
    return 0;
}
static void in_read(struct pcm *p)
{
    uint8_t b[512][8]; float f[512][2];
    for (int turns = 0; turns < 64; ++turns) {
        struct snd_xferi x = { .buf = b, .frames = COUNT(b) };
        const int r = ioctl(p->fd, SNDRV_PCM_IOCTL_READI_FRAMES, &x), n = r < 0 ? 0 : (int)x.result;
        if (r < 0 && errno == EAGAIN) return;
        if (r < 0 && errno == EPIPE) { ++p->xruns; if (pcm_go(p)) pcm_dead(p, strerror(errno)); return; }
        if (r < 0) { pcm_dead(p, strerror(errno)); return; }
        const uint8_t *q = b[0];
        for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) {
            if (p->fmt == SNDRV_PCM_FORMAT_S24_3LE) { f[i][c] = (float)(int32_t)((uint32_t)q[0] << 8 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 24) * 0x1p-31f; q += 3; }
            else { f[i][c] = (float)(int16_t)(q[0] | q[1] << 8) * 0x1p-15f; q += 2; }
        }
        for (int i = 0; i < n; ++i) p->peak = fmaxf(p->peak, fmaxf(fabsf(f[i][0]), fabsf(f[i][1])));
        ring_push(&p->in, (const float (*)[2])f, n);
        if (n < COUNT(b)) return;
    }
}
static int32_t s24(float v) { v *= 8388608.f; return v >= 8388607.f ? 8388607 : v <= -8388608.f ? -8388608 : (int32_t)lrintf(v); }
/* HDMI on a Pi takes digital-out (IEC 60958) words: 4 bits of where we are, 24 of sound, 4 of status */
static uint32_t iec_word(int32_t v, int right, unsigned frame)
{
    static const uint8_t status[24] = { 0x04, 0x82, 0, 0x02, 0x0b };        /* plain sound, 48 kHz, 24 bits */
    uint32_t w = ((uint32_t)v & 0xffffff) << 4;
    if (status[frame / 8] >> frame % 8 & 1) w |= 1u << 30;
    if (__builtin_parity(w)) w |= 1u << 31;
    return w | (right ? 4 : frame ? 2 : 8);
}
static float soft(float v)                        /* two loud boxes together: rounded off, not cut */
{
    const float a = fabsf(v);
    if (a <= .75f) return v;
    const float x = (a - .75f) * 4, y = .75f + .25f * x / (1 + x);
    return v < 0 ? -y : y;
}
static void out_mix(struct pcm *p, float (*f)[2], int n)        /* n frames of all the boxes, by this output's clock */
{
    static float one[512][2];
    for (int k = 0; k < COUNT(pcms); ++k) {
        struct pcm *b = &pcms[k]; struct rs *s = &p->from[k];
        if (!b->capture || atomic_load(&b->st) != P_READY || b->lane < 0) continue;
        if (s->gen != b->in.gen) { rs_start(s, b->rate, p->rate, b->rate / 200, b->rate / 30); s->gen = b->in.gen; }     /* 5 ms */
        const unsigned was = s->dry;
        rs_pull(&b->in, s, one, n);
        if (s->dry != was && s->target < b->rate / 30) s->target += b->rate / 1000;       /* the box's packets came later than that */
        for (int i = 0; i < n; ++i) { f[i][0] += one[i][0]; f[i][1] += one[i][1]; }
    }
    for (int i = 0; i < n; ++i) { f[i][0] = soft(f[i][0]); f[i][1] = soft(f[i][1]); }
}
static void out_write(struct pcm *p, int n)
{
    static float f[512][2]; static uint8_t b[512 * 8]; static uint32_t z = 1;
    while (n > 0) {
        const int k = n < 512 ? n : 512;
        memset(f, 0, sizeof f);
        if (p->going) out_mix(p, f, k);
        /* a soft low note, once, half a second after an output starts: it works, whatever the boxes send */
        for (int i = 0; i < k && p->going && set.messages && p->hello < p->rate * 2; ++i, ++p->hello) {
            const float t = (float)p->hello / (float)p->rate - .5f, up = t * 8 < 1 ? t * 8 : 1;
            if (t > 0) { const float v = .16f * up * (1.5f - t) / 1.5f * (sinf(691.15f * t) + .5f * sinf(1036.7f * t)); f[i][0] += v; f[i][1] += v; }
        }
        uint8_t *q = b;
        for (int i = 0; i < k; ++i) for (int c = 0; c < 2; ++c) {
            const int32_t v = s24(f[i][c]);
            if (p->fmt == SNDRV_PCM_FORMAT_IEC958_SUBFRAME_LE) { const uint32_t w = iec_word(v, c, (p->block + (unsigned)i) % 192); memcpy(q, &w, 4); q += 4; }
            else if (p->fmt == SNDRV_PCM_FORMAT_S24_3LE) { q[0] = (uint8_t)v; q[1] = (uint8_t)(v >> 8); q[2] = (uint8_t)(v >> 16); q += 3; }
            else {                                /* 16 bits, with a trace of noise, so that quiet sound fades evenly and silence is never quite still */
                z = z * 1664525 + 1013904223; const int32_t d = v + (int32_t)(z >> 24) + (int32_t)(z >> 16 & 255) - 127, s = d > 8388607 ? 32767 : d < -8388608 ? -32768 : d >> 8;
                q[0] = (uint8_t)s; q[1] = (uint8_t)(s >> 8); q += 2; }
        }
        p->block = (p->block + (unsigned)k) % 192; p->sent += (unsigned)k;
        struct snd_xferi x = { .buf = b, .frames = (unsigned)k };
        if (ioctl(p->fd, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x) < 0) { if (errno != EAGAIN && errno != EPIPE) pcm_dead(p, strerror(errno)); return; }
        n -= k;
    }
}
static void out_tick(struct pcm *p)
{
    struct snd_pcm_status s; memset(&s, 0, sizeof s);
    if (ioctl(p->fd, SNDRV_PCM_IOCTL_STATUS, &s)) { pcm_dead(p, strerror(errno)); return; }
    if (p->going && s.state != SNDRV_PCM_STATE_RUNNING) {
        if (s.state != SNDRV_PCM_STATE_XRUN) { pcm_dead(p, "it was taken away"); return; }
        ++p->xruns;                               /* it needs more in hand. The Pi 3's jack takes a lot at once when it starts */
        p->lead += p->out == O_JACK ? p->rate / 100 : p->lead / 2; if (p->lead > p->room * 3 / 4) p->lead = p->room * 3 / 4;
        p->going = 0;
    }
    if (!p->going) {
        if (pcm_go(p)) { pcm_dead(p, strerror(errno)); return; }
        out_write(p, p->lead);
        if (atomic_load(&p->st) != P_READY) return;
        if (ioctl(p->fd, SNDRV_PCM_IOCTL_START)) { pcm_dead(p, strerror(errno)); return; }
        p->going = 1;
        return;
    }
    /* what is still to be heard, with what the driver has already taken */
    const int ready = (int)s.delay < 0 ? 0 : (int)s.delay, want = p->lead - ready;
    if (p->out == O_USB && ready < p->rate / 2000) { ++p->xruns; if (p->lead < p->rate / 20) p->lead += p->rate / 1000; }     /* USB doesn't say that it ran out */
    if (want >= p->rate / (p->out == O_JACK ? 200 : 2000)) out_write(p, want < (int)s.avail ? want : (int)s.avail);
}

/* ---- the recorder: what the sound thread hands to the writer ---- */
#define REC (FS * 16)                             /* 16 seconds, for a stick that has to think */
static uint8_t (*rec_ring)[2][6];
static _Atomic uint64_t rec_w, rec_r;
static _Atomic int rec_going, rec_lost, rec_new;   /* rec_new: the R key */
static _Atomic int lane_kind[2];                  /* 0: nobody there */
static const char *_Atomic toast;                 /* a word for the TV, for a few seconds */
static void rec_push(float (*lane)[512][2], int n)
{
    if (!atomic_load(&rec_going)) return;
    const uint64_t w = atomic_load(&rec_w);
    if (w + (unsigned)n - atomic_load(&rec_r) > REC) { rec_lost += n; return; }          /* both files alike, so they stay in step */
    for (int i = 0; i < n; ++i) for (int l = 0; l < 2; ++l) for (int c = 0; c < 2; ++c) {
        const int32_t v = s24(lane[l][i][c]); uint8_t *q = rec_ring[(w + (unsigned)i) % REC][l] + c * 3;
        q[0] = (uint8_t)v; q[1] = (uint8_t)(v >> 8); q[2] = (uint8_t)(v >> 16);
    }
    atomic_store(&rec_w, w + (unsigned)n);
}
static void sound_in(void)                        /* what the boxes have sent */
{
    const int64_t t = now_ms();
    int seen[2] = { 0, 0 };
    for (int i = 0; i < COUNT(pcms); ++i) {
        struct pcm *p = &pcms[i];
        if (atomic_load(&p->st) != P_READY) continue;
        if (atomic_load(&p->stop)) { pcm_dead(p, "not wanted"); continue; }
        if (!p->capture) continue;
        if (!p->going) { if (pcm_go(p)) { pcm_dead(p, strerror(errno)); continue; } p->going = 1; }
        in_read(p);
        if (atomic_load(&p->st) != P_READY) continue;
        const int kind = p->card < 32 ? atomic_load(&card_kind[p->card]) : 1;
        if (p->lane < 0 && (kind > 1 || t - p->since > 5000)) {     /* CUdGEL the first file, IKLwA the second, when both can have it */
            int want = kind == 'I', used[2] = { 0, 0 };
            for (int k = 0; k < COUNT(pcms); ++k) if (pcms[k].capture && atomic_load(&pcms[k].st) == P_READY && pcms[k].lane >= 0) used[pcms[k].lane] = 1;
            if (used[want]) want ^= 1;
            if (!used[want]) p->lane = want;
        }
        if (p->lane >= 0) seen[p->lane] = kind ? kind : 1;
    }
    for (int l = 0; l < 2; ++l) atomic_store(&lane_kind[l], seen[l]);
}
static void sound_rec(int n)                      /* n up to 512 */
{
    static float lane[2][512][2];
    memset(lane, 0, sizeof lane);
    for (int i = 0; i < COUNT(pcms); ++i) if (atomic_load(&pcms[i].st) == P_READY && pcms[i].capture && pcms[i].lane >= 0) rs_pull(&pcms[i].in, &pcms[i].rec, lane[pcms[i].lane], n);
    rec_push(lane, n);
}
static void sound_out(void)
{
    for (int i = 0; i < COUNT(pcms); ++i) if (atomic_load(&pcms[i].st) == P_READY && !pcms[i].capture) out_tick(&pcms[i]);
}
static void *sound_thread(void *none)
{
    const struct sched_param sp = { .sched_priority = 15 };       /* behind the MIDI, ahead of the drawing */
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    struct timespec t0, t; clock_gettime(CLOCK_MONOTONIC, &t0); t = t0;
    uint64_t made = 0;
    for (;;) {
        t.tv_nsec += 1000000 - t.tv_nsec % 1000000;               /* the next millisecond; late ones are not made up for */
        if (t.tv_nsec >= 1000000000) { t.tv_nsec -= 1000000000; ++t.tv_sec; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, 0);
        clock_gettime(CLOCK_MONOTONIC, &t);
        sound_in();
        sound_out();
        const uint64_t due = (uint64_t)((int64_t)(t.tv_sec - t0.tv_sec) * 1000000 + (t.tv_nsec - t0.tv_nsec) / 1000) * (FS / 1000) / 1000;
        while (due - made >= FS / 200) { sound_rec(FS / 200); made += FS / 200; }
    }
    return none;
}

/* ---- opening and closing ---- */
static void *keeper_thread(void *none)
{
    static int64_t seen[32], again[32]; static int fails[32];
    int hdmi_was = 0;
    for (int64_t tell = now_ms() + 14000;;) {      /* in time for mirror-log.txt */
        int in[32] = { 0 }, out[32] = { 0 }, midi[32] = { 0 }, c, d; char x;
        const int64_t t = now_ms();
        DIR *dir = opendir("/dev/snd");
        for (struct dirent *e; dir && (e = readdir(dir));) {
            if (sscanf(e->d_name, "midiC%dD%d", &c, &d) == 2 && c < 32) midi[c] = 1;
            else if (sscanf(e->d_name, "pcmC%dD%d%c", &c, &d, &x) == 3 && c < 32 && !d) *(x == 'c' ? &in[c] : &out[c]) = 1;
        }
        if (dir) closedir(dir);
        const int hdmi = atomic_load(&hdmi_on), hdmi_new = hdmi != hdmi_was;
        hdmi_was = hdmi;
        int have[32] = { 0 };
        for (int i = 0; i < COUNT(pcms); ++i) {
            struct pcm *p = &pcms[i];
            if (atomic_load(&p->st) == P_DEAD) { close(p->fd); again[p->card] = t + 1000; atomic_store(&p->st, P_FREE); }
            if (atomic_load(&p->st) != P_READY) continue;
            have[p->card] = 1;
            if (!set.sound || (p->out == O_HDMI && (!set.sound_tv || hdmi_new))) atomic_store(&p->stop, 1);
        }
        for (c = 0; c < 32; ++c) {
            if (!in[c] && !out[c]) { seen[c] = 0; again[c] = 0; fails[c] = 0; continue; }
            if (!seen[c]) seen[c] = t;
            /* a box plays into the Pi. Any other card is an output, once it is sure that no MIDI comes with it */
            const int box = midi[c] && in[c] && atomic_load(&card_kind[c]);
            if (have[c] || !set.sound || t < again[c] || (!box && (midi[c] || !out[c] || t - seen[c] < 1000))) continue;
            char path[40]; snprintf(path, sizeof path, "/dev/snd/controlC%d", c);
            const int ctl = open(path, O_RDWR | O_CLOEXEC);
            struct snd_ctl_card_info ci = { 0 };
            if (ctl < 0 || ioctl(ctl, SNDRV_CTL_IOCTL_CARD_INFO, &ci)) { if (ctl >= 0) close(ctl); continue; }
            const int kind = !strncmp((char *)ci.driver, "vc4", 3) ? O_HDMI : !strncmp((char *)ci.driver, "bcm2835", 7) ? O_JACK : O_USB;
            if (kind == O_HDMI && hdmi_new) { fails[c] = 0; again[c] = t + 1000; }
            if (kind == O_HDMI && (!set.sound_tv || !hdmi || t < again[c] || fails[c] > 3)) { close(ctl); continue; }
            struct pcm *p = 0;
            for (int i = 0; i < COUNT(pcms); ++i) if (atomic_load(&pcms[i].st) == P_FREE) { p = &pcms[i]; break; }
            if (!p) { close(ctl); break; }
            say("sound card %d: %s", c, ci.longname);
            mixer_set(ctl, box); close(ctl);
            snprintf(path, sizeof path, "/dev/snd/pcmC%dD0%c", c, box ? 'c' : 'p');
            p->fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
            p->card = c; p->capture = box; p->out = box ? O_USB : kind; p->lane = -1; p->going = 0; p->hello = 0; p->xruns = 0; p->peak = 0; p->since = t; p->block = 0;
            int ok = 0;
            if (p->fd >= 0) {
                static const int FMT[] = { SNDRV_PCM_FORMAT_S24_3LE, SNDRV_PCM_FORMAT_S16_LE }, RATE[2][2] = { { 48000, 44100 }, { 44100, 48000 } };
                if (kind == O_HDMI) ok = !pcm_setup(p, SNDRV_PCM_FORMAT_IEC958_SUBFRAME_LE, FS);
                else for (int k = 0; k < 4 && !ok; ++k) ok = !pcm_setup(p, FMT[k & 1], RATE[box][k >> 1]);
            }
            if (!ok) {
                say("sound card %d: can't use it: %s%s", c, strerror(errno), kind == O_HDMI ? " (the converter or TV may not take sound)" : "");
                if (p->fd >= 0) close(p->fd);
                again[c] = t + (++fails[c] > 3 ? 30000 : 3000);
                continue;
            }
            if (box) { static unsigned gen; p->in.w = 0; p->in.gen = ++gen; rs_start(&p->rec, p->rate, FS, p->rate / 50, RING / 4); }
            memset(p->from, 0, sizeof p->from); p->sent = 0;
            p->lead = p->rate * (p->out == O_JACK ? set.jack_ms : p->out == O_HDMI ? 12 : 5) / 1000;
            if (p->lead > p->room / 2) p->lead = p->room / 2;
            fails[c] = 0; atomic_store(&p->stop, 0); atomic_store(&p->st, P_READY);
        }
        if (t >= tell) {
            tell = t + 60000;
            for (int i = 0; i < COUNT(pcms); ++i) if (atomic_load(&pcms[i].st) == P_READY) {
                const struct pcm *p = &pcms[i];
                const double secs = (double)(t - p->since + 1) / 1000;
                if (p->capture) say("sound card %d: %.0f frames a second, clock off by %.0f ppm, %u gaps, the loudest it sent: %.0f dB%s", p->card, (double)p->in.w / secs, p->rec.trim * 1e6, p->xruns, 20 * log10(p->peak + 1e-7), p->peak < 1e-4f ? ", silence" : "");
                else say("sound card %d: %.0f frames a second, %u gaps, %d ms kept ready", p->card, (double)p->sent / secs, p->xruns, p->lead * 1000 / p->rate);
                for (int k = 0; k < COUNT(pcms) && !p->capture; ++k) if (pcms[k].capture && atomic_load(&pcms[k].st) == P_READY && p->from[k].gen == pcms[k].in.gen)
                    say("   from card %d: %.1f ms in hand, ran dry %u times", pcms[k].card, p->from[k].target * 1000. / pcms[k].rate, p->from[k].dry);
            }
        }
        usleep(500000);
    }
    return none;
}

/* ---- the files ---- */
#ifndef STICK
#define STICK "/stick"
#endif
#define FOLDER STICK "/FM1-recordings"
static struct { int fd[2]; uint64_t frames; } take = { { -1, -1 }, 0 };
static int wav_head(int fd, uint64_t frames)      /* written ahead of time and again every 2 seconds, so a pulled plug costs that much */
{
    const uint32_t bytes = (uint32_t)(frames * 6), riff = bytes + 36;
    uint8_t h[44] = "RIFF....WAVEfmt \x10\0\0\0\x01\0\x02\0....\0\0\0\0\x06\0\x18\0data";
    const uint32_t rate = FS, per = FS * 6;
    memcpy(h + 4, &riff, 4); memcpy(h + 24, &rate, 4); memcpy(h + 28, &per, 4); memcpy(h + 40, &bytes, 4);
    return pwrite(fd, h, 44, 0) == 44 ? 0 : -1;
}
static int take_save(void)
{
    int bad = 0;
    for (int l = 0; l < 2; ++l) if (take.fd[l] >= 0) bad |= wav_head(take.fd[l], take.frames) | fsync(take.fd[l]);
    return bad;
}
static int take_end(void)
{
    const int bad = take_save();
    for (int l = 0; l < 2; ++l) if (take.fd[l] >= 0) { bad ? 0 : say("recorded %.1f s", (double)take.frames / FS); close(take.fd[l]); take.fd[l] = -1; }
    take.frames = 0;
    return bad;
}
static int take_start(const int *kind)
{
    int no = 0; char path[200];
    mkdir(FOLDER, 0777);
    DIR *d = opendir(FOLDER);
    for (struct dirent *e; d && (e = readdir(d));) { int k; if (sscanf(e->d_name, "take-%d-", &k) == 1 && k > no) no = k; }
    if (!d) return -1;
    closedir(d);
    for (int l = 0; l < 2; ++l) if (kind[l]) {
        const char *name = kind[l] == 'C' ? "CUdGEL" : kind[l] == 'I' ? "IKLwA" : "FM1";
        snprintf(path, sizeof path, kind[0] == kind[1] || kind[l] == 1 ? FOLDER "/take-%03d-%s-%d.wav" : FOLDER "/take-%03d-%s.wav", no + 1, name, l + 1);
        take.fd[l] = open(path, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (take.fd[l] < 0 || wav_head(take.fd[l], 0) || lseek(take.fd[l], 44, SEEK_SET) != 44) return -1;
        say("recording %s", path);
    }
    d = opendir(FOLDER); if (d) { fsync(dirfd(d)); closedir(d); }
    take.frames = 0;
    return 0;
}
static int take_write(void)                       /* what the ring holds; frames, or -1 */
{
    static uint8_t b[2][8192][6];
    const uint64_t r = atomic_load(&rec_r); uint64_t n = atomic_load(&rec_w) - r;
    if (n > 8192) n = 8192;
    for (uint64_t i = 0; i < n; ++i) for (int l = 0; l < 2; ++l) memcpy(b[l][i], rec_ring[(r + i) % REC][l], 6);
    atomic_store(&rec_r, r + n);
    for (int l = 0; l < 2; ++l) if (take.fd[l] >= 0 && write(take.fd[l], b[l], n * 6) != (ssize_t)(n * 6)) return -1;
    take.frames += n;
    return (int)n;
}
static int stick_find(char *dev, size_t size)     /* the first USB stick with files on it that isn't the card */
{
    char boot[64] = ""; FILE *f = fopen("/run/card", "r");
    if (f) { if (!fgets(boot, sizeof boot, f)) boot[0] = 0; boot[strcspn(boot, "\n")] = 0; fclose(f); }
    for (char c = 'a'; c <= 'h'; ++c) for (int part = 0; part < 5; ++part) {
        if (part) snprintf(dev, size, "/dev/sd%c%d", c, part); else snprintf(dev, size, "/dev/sd%c", c);
        if (!strncmp(boot, dev, 8) || access(dev, F_OK)) continue;
        if (!mount(dev, STICK, "exfat", MS_NOATIME, "") || !mount(dev, STICK, "vfat", MS_NOATIME, "")) return 1;
    }
    return 0;
}
static void *rec_thread(void *none)
{
    enum { NONE, IDLE, TAKING, OVER } st = NONE;     /* no stick; stick, no FM-1; recording; full or broken, until it is pulled */
    char dev[24]; int kind[2] = { 0, 0 }, cand[2] = { 0, 0 };
    int64_t look = 0, still = 0, saved = 0;
    mkdir(STICK, 0777);
    for (;; usleep(100000)) {
        const int64_t t = now_ms();
        int now[2] = { atomic_load(&lane_kind[0]), atomic_load(&lane_kind[1]) };
        if (memcmp(now, cand, sizeof now)) { memcpy(cand, now, sizeof now); still = t; }
        const char *fail = 0;
        if (st == NONE) {
            if (!set.record || t < look) continue;
            look = t + 1000;
            if (stick_find(dev, sizeof dev)) { say("USB stick %s", dev); st = IDLE; atomic_store(&toast, "STICK READY"); }
            continue;
        }
        if (access(dev, F_OK)) {                     /* pulled */
            atomic_store(&rec_going, 0);
            for (int l = 0; l < 2; ++l) if (take.fd[l] >= 0) { close(take.fd[l]); take.fd[l] = -1; }
            umount2(STICK, MNT_DETACH); say("the USB stick is gone"); st = NONE;
            continue;
        }
        if (st == OVER) continue;
        struct statvfs v;
        const int room = !statvfs(STICK, &v) && (uint64_t)v.f_bavail * v.f_bsize > 64u << 20;
        if (st == IDLE) {
            atomic_store(&rec_new, 0);
            if (!set.record || (!now[0] && !now[1]) || t - still < 3000) continue;       /* let both arrive */
            if (!room) fail = "STICK FULL";
            else if (take_start(now)) fail = "CAN'T RECORD";
            else {
                memcpy(kind, now, sizeof kind); atomic_store(&rec_lost, 0); saved = t;
                atomic_store(&rec_r, atomic_load(&rec_w)); atomic_store(&rec_going, 1);
                st = TAKING; atomic_store(&toast, "RECORDING");
            }
        } else {
            /* a box that has just come, the R key, or as long as a file can be: the next take */
            const int more = t - still >= 3000 && ((now[0] && now[0] != kind[0]) || (now[1] && now[1] != kind[1]));
            const int next = atomic_exchange(&rec_new, 0) || more || !set.record || take.frames > 0xf0000000u / 6;
            if (!next && t - saved < 2000) continue;     /* all at once, so that a pulled plug hardly ever meets a stick half written */
            saved = t;
            int n; while ((n = take_write()) == 8192) { }
            if (n < 0) fail = room ? "CAN'T RECORD" : "STICK FULL";
            else if (take_save()) fail = "CAN'T RECORD";
            const int lost = atomic_exchange(&rec_lost, 0); if (lost) say("the stick is too slow: %d ms lost", lost / (FS / 1000));
            if (!fail && !room) fail = "STICK FULL";
            if (!fail && next) { atomic_store(&rec_going, 0); if (take_end()) fail = "CAN'T RECORD"; else { st = IDLE; look = 0; } }
        }
        if (fail) { say("%s (%s)", fail, strerror(errno)); atomic_store(&rec_going, 0); take_end(); sync(); st = OVER; atomic_store(&toast, fail); }
    }
    return none;
}
static void sound_start(void)
{
    static void *(*const f[])(void *) = { sound_thread, keeper_thread, rec_thread };
    kernel_make();
    rec_ring = calloc(REC, sizeof *rec_ring);
    for (int i = 0; i < COUNT(f); ++i) { pthread_t t; if (!rec_ring || pthread_create(&t, 0, f[i], 0)) { say("no sound: out of memory"); return; } }
}
