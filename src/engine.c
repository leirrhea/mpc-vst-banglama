/* Baglama+ MPC port engine (MPC OS VST2 port of the closed-source SynthEdit VST2 "Baglama+").
 *
 * Behaviour reconstructed from black-box observation of the original DLL (32-bit logging host + REAPER 7.86
 * x64 via reaper_host32) and from the SoundFont carved out of its runtime heap ("Baglama.sf2", 29000 Hz,
 * 6 mono samples). Evidence and measurements: docs/REVERSE_ENGINEERING.md.
 *
 *   - 18 VST parameters in the original alphabetical order (names, ranges, defaults, display curves).
 *   - MIDI notes 36..84 inclusive sound (outside: silent). The SoundFont instrument has two velocity layers
 *     (split at velocity 111) and six key zones (SF2 keyRange / velRange / overridingRootKey):
 *       vel >= 111: keys 36..52 -> #BagA2 (root 46), 53..63 -> #BagA3 (root 58), 64..84 -> #BagA4 (root 70)
 *       vel <= 110: keys 36..54 -> BagG30  (root 55), 55..72 -> BagE4  (root 64), 73..84 -> BagE5  (root 64)
 *     The zone is chosen from the pitch including pitch bend and tuning (the original selects by the bent
 *     pitch), and the sample plays at (29000/44100) * 2^((pitch - root)/12). Since 1.3.0 the reconstruction
 *     is an 8-tap Hann-windowed-sinc interpolator (interp_table.h), fitted to the original renders (0.13 %
 *     error vs 2-4 % for the earlier linear interpolation). The SoundFont global low-pass generator
 *     (initialFilterFc=13508 = 20.0 kHz per the SF2 absolute-cents formula, i.e. effectively open: the
 *     original renders are flat to 22 kHz after the Hann-sinc kernel) is not an extra filter in the
 *     original; docs/REVERSE_ENGINEERING.md records the measurement. The output gain trim 0.9812 matches
 *     the original renders' absolute level (e.g. note 84: port/orig RMS was 1.0187 with Hann-sinc alone).
 *     The original's output lags the sample by 3 output samples, reproduced here.
 *   - Twelve per-pitch-class quarter-tone flat switches (original display "-0.042" on = -1/24 octave =
 *     -50 cents, measured -49.3..-49.9): Ab, B, Bb, C, Db, E, Eb, F, G, Gb, Pitch (=A) and d (=D).
 *   - "Input 2" is the master level: display 0..0.5 -> gain 0..1 (default 0.48 -> 0.96).
 *   - Velocity is a linear gain: vel/100 on top of the SF2 sample level (measured on both layers).
 *   - MIDI pitch bend = (bend/8192) * PB Range semitones (PB Range 0..12, default 1); bend persists.
 *   - ADSR envelope with SynthEdit's exponential time mapping (display value d -> T = 0.01 * 2^d seconds):
 *       Attack  (-10..10): linear ramp 0->1 over T_A; default -10 (about 10 us, instant).
 *       Decay   (0..10):   linear ramp 1 -> Sustain over T_D (measured coefficient ~0.0075 * 2^d).
 *       Sustain (0..10):   sustain level = display / 10 (0..1); default 3.15 -> 0.315.
 *       Release (0..10):   linear fade from the current level to 0 over T_R = 0.01 * 2^R (measured).
 *   - Same-note retrigger replaces the sounding voice (measured); at least 20 simultaneous voices.
 *
 * Port additions (appended parameters 18..24; indices 0..17 stay the original instrument's):
 *   - makam (18): Arel-Ezgi-Uzdilek 53-TET scale mapping + tuning for 14 Turkish makams (plus Off).
 *     Selecting a makam maps keyboard notes onto its seven scale degrees relative to the named tonic (input
 *     white keys play the scale in order, black keys snap to the nearest mapped degree) and tunes them at
 *     their 53-comma positions (1 comma = 1200/53 cents). While a makam is selected the original 12 note-flat
 *     switches are disabled; they only apply with Makam Off. Tables below; sources/notes in
 *     docs/REVERSE_ENGINEERING.md.
 *   - trem_rate (19) / trem_depth (20): smooth mizrap-roll tremolo — a continuous-phase amplitude pulse at
 *     trem_rate Hz, dipping from full gain to 1 - trem_depth and back (rate 0 or depth 0 = off). The sample
 *     keeps playing continuously (no retrigger/clicks; 1.1.0's sample-restart version sounded like a buzz).
 *   - rev_mix (21) / rev_size (22): Freeverb-style stereo room (8 damped combs + 4 allpasses per channel,
 *     right bank delayed 23 samples); 0 mix = bypass, so the default sound is the original dry one.
 *   - body (23) / bright (24): low shelf (180 Hz) and high shelf (3200 Hz) in dB, 0 dB = bypass.
 *
 * State ("state" key) is a compact text chunk "BGL1" + the NP parameter values, so effGetChunk/effSetChunk
 * round-trip. A chunk with only the original 18 values still loads: the appended seven stay at their defaults.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "engine.h"
#include "samples.h"
#include "interp_table.h"

#define NP 25
#define MAXV 32
#define SR 44100.0
#define DELAY_OUT 3.0   /* measured output delay of the original, in output samples at 44.1 kHz */
#define BGL_PI 3.14159265358979323846

/* ---- Arel-Ezgi-Uzdilek 53-TET makam tuning and scale mapping ------------------------------------ */
/* One Holdrian comma = 1200/53 cents. Each makam is a 7-degree scale anchored at its named tonic:
 * MAKAM_COMMA holds the comma steps of degrees 0..6 above the tonic (degree 7 = next tonic = 53 commas).
 * Incoming keyboard notes are mapped to scale degrees relative to the tonic's natural white-key scale
 * (input white keys = the seven makam degrees, so pressing A..G on a tonic key plays the makam scale);
 * black keys snap to the nearest makam pitch. The mapped pitch is tuned with the 53-TET comma values, so
 * selecting a makam changes the notes produced by the same keys. */
#define MAKAM_COUNT 15   /* Off + 14 makams (original 9 + Cargah, Buselik, Karcigar, Nikriz, Hicazkar) */
#define BGL_COMMA_CENTS (1200.0 / 53.0)

static const int MAKAM_TONIC_PC[MAKAM_COUNT] = {
    9,   /* Off (unused) */
    7,   /* Rast (G) */
    9,   /* Ussak (A) */
    9,   /* Huseyni (A) */
    9,   /* Hicaz (A) */
    11,  /* Segah (B) */
    9,   /* Saba (A) */
    7,   /* Nihavend (G) */
    9,   /* Kurdi (A) */
    11,  /* Huzzam (B) */
    0,   /* Cargah (C) */
    9,   /* Buselik (A) */
    9,   /* Karcigar (A) */
    7,   /* Nikriz (G) */
    2    /* Hicazkar (D) */
};

static const int MAKAM_COMMA[MAKAM_COUNT][7] = {
    { 0, 0, 0, 0, 0, 0, 0 },           /* Off */
    { 0, 9, 17, 22, 31, 40, 48 },      /* Rast (G):     steps 9-8-5-9-9-8-5 */
    { 0, 8, 13, 22, 31, 35, 44 },      /* Ussak (A):    steps 8-5-9-9-4-9-9 */
    { 0, 8, 13, 22, 31, 39, 44 },      /* Huseyni (A):  steps 8-5-9-9-8-5-9 */
    { 0, 5, 17, 22, 31, 39, 44 },      /* Hicaz (A):    steps 5-12-5-9-8-5-9 */
    { 0, 5, 14, 23, 31, 36, 45 },      /* Segah (B):    steps 5-9-9-8-5-9-8 */
    { 0, 8, 13, 18, 30, 35, 44 },      /* Saba (A):     steps 8-5-5-12-5-9-9 */
    { 0, 9, 13, 22, 31, 35, 44 },      /* Nihavend (G): steps 9-4-9-9-4-9-9 */
    { 0, 4, 13, 22, 31, 35, 44 },      /* Kurdi (A):    steps 4-9-9-9-4-9-9 */
    { 0, 5, 14, 19, 31, 36, 45 },      /* Huzzam (B):   steps 5-9-5-12-5-9-8 */
    { 0, 9, 18, 22, 31, 40, 49 },      /* Cargah (C):   steps 9-9-4-9-9-9-4 */
    { 0, 9, 13, 22, 31, 36, 48 },      /* Buselik (A):  Hicaz form, steps 9-4-9-9-5-12-5 */
    { 0, 8, 13, 22, 27, 39, 44 },      /* Karcigar (A): steps 8-5-9-5-12-5-9 */
    { 0, 9, 13, 26, 31, 40, 48 },      /* Nikriz (G):   steps 9-4-13-5-9-8-5 */
    { 0, 5, 17, 22, 31, 36, 48 }       /* Hicazkar (D): Zirguleli Hicaz, steps 5-12-5-9-5-12-5 */
};

/* input semitone remainder r (0..11 above the tonic) -> scale degree 0..6 for the natural white keys of
 * the tonic; -1 = black key (snapped to the nearest mapped scale pitch). Rows cover every tonic used
 * above (C, D, G, A, B are all white keys). */
static const int MAKAM_KEY_DEG[5][12] = {
    /* tonic C: C D E F G A B */ { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 },
    /* tonic D: D E F G A B C */ { 0, -1, 1,  2, -1, 3, -1, 4, -1, 5,  6, -1 },
    /* tonic G: G A B C D E F */ { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5,  6, -1 },
    /* tonic A: A B C D E F G */ { 0, -1, 1,  2, -1, 3, -1, 4,  5, -1, 6, -1 },
    /* tonic B: B C D E F G A */ { 0,  1, -1, 2, -1, 3,  4, -1, 5, -1,  6, -1 }
};
static const int MAKAM_KEY_ROW[12] = { 0, 0, 1, 0, 0, 0, 0, 2, 0, 3, 0, 4 }; /* by tonic pitch class */

/* ---- Freeverb-style stereo reverb ---------------------------------------------------------------- */
#define RV_NCOMB 8
#define RV_NAP 4
#define RV_SPREAD 23                        /* samples between the left and right comb/allpass banks */
#define RV_COMB_MAX (1617 + RV_SPREAD + 1)  /* longest comb + stereo spread + 1 (index wrap) */
#define RV_AP_MAX (556 + RV_SPREAD + 1)
#define RV_FIXEDGAIN 0.015f

static const int RV_COMB_L[RV_NCOMB] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
static const int RV_AP_L[RV_NAP] = { 556, 441, 341, 225 };

typedef struct { double b0, b1, b2, a1, a2, z1, z2; } biquad_t;

typedef struct {
    int active, releasing;
    int note, zone;
    const int16_t *smp;
    int len;
    double pos;          /* sample index (fractional); starts negative for the output delay */
    double inc;          /* sample increment at note-on (incl. bend/tuning then) */
    double bend0;        /* pitch bend value (-1..1) when the note started */
    double t;            /* seconds since note-on (real time) */
    double t_off;        /* seconds since note-on at note-off, <0 while held */
    float env_at_off;    /* envelope value at note-off */
    float velgain;
    double trem_ph;      /* tremolo oscillator phase 0..1 (0 = full-gain peak, 0.5 = dip) */
} voice_t;

/* Fitted against original DLL renders after switching to the original's Hann-sinc interpolator: the
 * original's output level is 0.9812 of the port's display/0.5 master model (flat spectrum, all notes). */
#define BGL_OUTPUT_TRIM 0.9812f

typedef struct {
    float p[NP];         /* parameter values in the port's display units (as params.json) */
    voice_t v[MAXV];
    double bend;         /* -1..1 */
    /* tone (body/bright) */
    biquad_t body_f, bright_f;
    float body_last, bright_last;
    int tone_on;
    /* reverb */
    float comb[2][RV_NCOMB][RV_COMB_MAX];
    float comb_lp[2][RV_NCOMB];
    float ap[2][RV_NAP][RV_AP_MAX];
    int rev_idx_c[2][RV_NCOMB];
    int rev_idx_a[2][RV_NAP];
    int rev_on;
    float rev_fb;
} bgl_t;

static const float DEF[NP] = {
    0, -10, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 0.48f, 1, 0, 3.45f, 3.15f, 0,
    0, 0, 0.55f, 0, 0.5f, 0, 0
};

/* pitch class (note % 12) -> parameter index of its quarter-tone switch */
static const int TUNE_PARAM[12] = {
    4,  /* C  -> c */
    5,  /* Db -> db */
    17, /* D  -> d */
    8,  /* Eb -> eb */
    7,  /* E  -> e */
    9,  /* F  -> f */
    11, /* Gb -> gb */
    10, /* G  -> g */
    0,  /* Ab -> ab */
    14, /* A  -> pitch */
    3,  /* Bb -> bb */
    2   /* B  -> b */
};

static const char *KEYS[NP] = {
    "ab", "attack", "b", "bb", "c", "db", "decay", "e", "eb", "f", "g", "gb",
    "input2", "pb_range", "pitch", "release", "sustain", "d",
    "makam", "trem_rate", "trem_depth", "rev_mix", "rev_size", "body", "bright"
};

static const char *MAKAM_NAMES[MAKAM_COUNT] = {
    "Off", "Rast (G)", "Ussak (A)", "Huseyni (A)", "Hicaz (A)",
    "Segah (B)", "Saba (A)", "Nihavend (G)", "Kurdi (A)", "Huzzam (B)",
    "Cargah (C)", "Buselik (A)", "Karcigar (A)", "Nikriz (G)", "Hicazkar (D)"
};

static int is_switch(int i) {
    return i == 0 || i == 2 || i == 3 || i == 4 || i == 5 || i == 7 || i == 8 || i == 9 || i == 10 || i == 11 || i == 14 || i == 17;
}

static void *create(const char *dir) {
    (void)dir;
    bgl_t *b = calloc(1, sizeof *b);
    if (!b) return NULL;
    memcpy(b->p, DEF, sizeof DEF);
    return b;
}

static void destroy(void *inst) { free(inst); }

static void all_notes_off(bgl_t *b) {
    for (int i = 0; i < MAXV; i++) b->v[i].active = 0;
}

/* ---------------- ADSR (SynthEdit-style, see file header) ---------------- */
static double env_time(float display) {          /* T = 0.01 * 2^display s, clamped to sane bounds */
    double d = display;
    if (d < -10.0) d = -10.0;
    if (d > 12.0) d = 12.0;
    return 0.01 * pow(2.0, d);
}
static double decay_time(float display) {
    double d = display;
    if (d < 0.0) d = 0.0;
    if (d > 12.0) d = 12.0;
    return 0.0075 * pow(2.0, d);
}
static float adsr_level(const bgl_t *b, double t) {
    double T_A = env_time(b->p[1]);
    double T_D = decay_time(b->p[6]);
    float S = b->p[16] / 10.0f;
    if (S < 0.0f) S = 0.0f;
    if (S > 1.0f) S = 1.0f;
    if (t < T_A) return (float)(t / T_A);
    double td = t - T_A;
    if (td < T_D) return (float)(1.0 - (1.0 - S) * td / T_D);
    return S;
}

/* ---------------- makam tuning and scale mapping ---------------- */
static int makam_index(const bgl_t *b) {
    int m = (int)lrintf(b->p[18]);
    if (m < 0) m = 0;
    if (m >= MAKAM_COUNT) m = MAKAM_COUNT - 1;
    return m;
}

/* Map a 12-TET keyboard note onto the makam's scale (in MIDI semitones as a double, including the 53-TET
 * comma tuning). The tonic in octave 4 anchors the scale; white keys of the tonic's natural scale map to
 * the seven degrees (in order) and black keys go to the nearest mapped scale pitch. */
static double makam_map_note(int m, int note) {
    int tpc = MAKAM_TONIC_PC[m];
    int ref = 48 + tpc;                    /* tonic note in octave 4 (C4 60 .. B4 71) */
    int row = MAKAM_KEY_ROW[tpc];
    int s = note - ref, oct = s / 12, r = s % 12;
    if (r < 0) { r += 12; oct -= 1; }
    int d = MAKAM_KEY_DEG[row][r];
    double c;
    if (d >= 0) {
        c = MAKAM_COMMA[m][d] * BGL_COMMA_CENTS;
    } else {
        double x = r * 100.0, best = 1e18;
        int bd = 0;
        for (int k = 0; k <= 7; k++) {      /* degree 7 = next tonic at 1200 cents */
            double ck = (k == 7 ? 1200.0 : MAKAM_COMMA[m][k] * BGL_COMMA_CENTS);
            double dd = fabs(x - ck);
            if (dd < best) { best = dd; bd = k; }
        }
        if (bd == 7) { oct += 1; bd = 0; }
        d = bd;
        c = MAKAM_COMMA[m][d] * BGL_COMMA_CENTS;
    }
    return (double)ref + 12.0 * oct + c / 100.0;
}

/* ---------------- SoundFont instrument zones (see sf2parse report) ---------------- */
typedef struct { const int16_t *smp; int len, root; } zone_t;
static void pick_zone(int vel, double pitch, const int16_t **smp, int *len, int *root) {
    static const int16_t *const SM[6] = { s_a2, s_a3, s_a4, s_e4, s_e5, s_g30 };
    static const int LEN[6] = { S_A2_N, S_A3_N, S_A4_N, S_E4_N, S_E5_N, S_G30_N };
    static const int ROOT[6] = { 46, 58, 70, 64, 64, 55 };
    int z;
    if (vel >= 111) z = pitch <= 52.0 ? 0 : pitch <= 63.0 ? 1 : 2;
    else            z = pitch <= 54.0 ? 5 : pitch <= 72.0 ? 3 : 4;
    *smp = SM[z]; *len = LEN[z]; *root = ROOT[z];
}

static void midi(void *inst, const uint8_t *m, int len) {
    bgl_t *b = inst;
    if (len < 1) return;
    int st = m[0] & 0xf0;
    if (st == 0x90 && len >= 3 && m[2] > 0) {
        int note = m[1];
        if (note < 36 || note > 84) return;
        /* original picks the sample zone from pitch including bend and the quarter-tone switch; a selected
         * makam first maps the played key onto its scale (tuned in 53-TET), then bend and any manual
         * quarter-tone switch (still keyed by the played note class) apply on top */
        int mk = makam_index(b);
        double pitch = mk > 0 ? makam_map_note(mk, note) : (double)note;
        pitch += b->bend * b->p[13];
        /* the 12 note-flat switches only work with Makam Off; a selected makam disables them (the skin
         * hides the note buttons and shows the disabled panel while a makam is active) */
        if (mk == 0 && b->p[TUNE_PARAM[note % 12]] >= 0.5f) pitch -= 0.5;
        const int16_t *smp; int slen, root;
        pick_zone(m[2], pitch, &smp, &slen, &root);
        double ratio = (BGL_SAMPLE_RATE / SR) * pow(2.0, (pitch - (double)root) / 12.0);
        /* same-note retrigger replaces the sounding voice (measured); otherwise a free voice or steal */
        voice_t *v = NULL;
        for (int i = 0; i < MAXV; i++)
            if (b->v[i].active && !b->v[i].releasing && b->v[i].note == note) { v = &b->v[i]; break; }
        if (!v) for (int i = 0; i < MAXV; i++) if (!b->v[i].active) { v = &b->v[i]; break; }
        if (!v) v = &b->v[0];
        memset(v, 0, sizeof *v);
        v->active = 1; v->note = note; v->zone = root;
        v->smp = smp; v->len = slen;
        v->pos = -DELAY_OUT * ratio;   /* 3-output-sample delay of the original */
        v->inc = ratio; v->bend0 = b->bend; v->velgain = m[2] / 100.0f;
        v->t = 0.0; v->t_off = -1.0; v->trem_ph = 0.0;
    } else if (st == 0x80 || (st == 0x90 && len >= 3 && m[2] == 0)) {
        if (len < 2) return;
        int note = m[1];
        for (int i = 0; i < MAXV; i++) {
            voice_t *v = &b->v[i];
            if (v->active && !v->releasing && v->note == note) {
                v->releasing = 1; v->t_off = v->t;
                v->env_at_off = adsr_level(b, v->t);
            }
        }
    } else if (st == 0xe0 && len >= 3) {
        int val = ((m[2] << 7) | (m[1] & 0x7f)) - 8192;
        b->bend = val / 8192.0;
    } else if (st == 0xb0 && len >= 3) {
        if (m[1] == 120 || m[1] == 123) all_notes_off(b);
    }
}

/* ---------------- tone: RBJ biquad shelves (0 dB = bypass) ---------------- */
static void biquad_shelf(biquad_t *q, double freq, double db, int high) {
    double A = pow(2.0, (double)db * (3.3219280948873623 / 40.0));  /* 10^(db/40); pow(2,.) keeps the old glibc symbol */
    double w0 = 2.0 * BGL_PI * freq / SR;
    double cw = cos(w0), sw = sin(w0);
    double alpha = sw * 0.5 * sqrt(2.0);       /* shelf slope S = 1 */
    double sa = 2.0 * sqrt(A) * alpha;
    double b0, b1, b2, a0, a1, a2;
    if (!high) {
        b0 = A * ((A + 1) - (A - 1) * cw + sa);
        b1 = 2 * A * ((A - 1) - (A + 1) * cw);
        b2 = A * ((A + 1) - (A - 1) * cw - sa);
        a0 = (A + 1) + (A - 1) * cw + sa;
        a1 = -2 * ((A - 1) + (A + 1) * cw);
        a2 = (A + 1) + (A - 1) * cw - sa;
    } else {
        b0 = A * ((A + 1) + (A - 1) * cw + sa);
        b1 = -2 * A * ((A - 1) + (A + 1) * cw);
        b2 = A * ((A + 1) + (A - 1) * cw - sa);
        a0 = (A + 1) - (A - 1) * cw + sa;
        a1 = 2 * ((A - 1) - (A + 1) * cw);
        a2 = (A + 1) - (A - 1) * cw - sa;
    }
    q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = a1 / a0; q->a2 = a2 / a0;
}

static double biquad_run(biquad_t *q, double x) {
    double y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static void tone_update(bgl_t *b) {
    float body = b->p[23], bright = b->p[24];
    int on = fabsf(body) > 1e-4f || fabsf(bright) > 1e-4f;
    if (on && (fabsf(body - b->body_last) > 1e-6f || fabsf(bright - b->bright_last) > 1e-6f || !b->tone_on)) {
        biquad_shelf(&b->body_f, 180.0, (double)body, 0);
        biquad_shelf(&b->bright_f, 3200.0, (double)bright, 1);
        b->body_last = body;
        b->bright_last = bright;
    }
    if (on != b->tone_on) {                    /* clean state when the shelves switch in or out */
        b->body_f.z1 = b->body_f.z2 = 0.0;
        b->bright_f.z1 = b->bright_f.z2 = 0.0;
    }
    b->tone_on = on;
}

/* ---------------- Freeverb-style stereo reverb ---------------- */
static void reverb_reset(bgl_t *b) {
    memset(b->comb, 0, sizeof b->comb);
    memset(b->comb_lp, 0, sizeof b->comb_lp);
    memset(b->ap, 0, sizeof b->ap);
    memset(b->rev_idx_c, 0, sizeof b->rev_idx_c);
    memset(b->rev_idx_a, 0, sizeof b->rev_idx_a);
}

/* one mono input sample -> stereo wet outputs (Freeverb comb/allpass bank, damped feedback) */
static void reverb_sample(bgl_t *b, float x, float *wl, float *wr) {
    const float damp = 0.25f, damp1 = 1.0f - damp;
    const float fb = b->rev_fb;
    float in = x * RV_FIXEDGAIN;
    float w[2];
    for (int c = 0; c < 2; c++) {
        float sum = 0.0f;
        for (int j = 0; j < RV_NCOMB; j++) {
            int len = RV_COMB_L[j] + (c ? RV_SPREAD : 0);
            int idx = b->rev_idx_c[c][j];
            float out = b->comb[c][j][idx];
            b->comb_lp[c][j] = out * damp1 + b->comb_lp[c][j] * damp;
            b->comb[c][j][idx] = in + b->comb_lp[c][j] * fb;
            if (++idx >= len) idx = 0;
            b->rev_idx_c[c][j] = idx;
            sum += out;
        }
        for (int j = 0; j < RV_NAP; j++) {
            int len = RV_AP_L[j] + (c ? RV_SPREAD : 0);
            int idx = b->rev_idx_a[c][j];
            float bufout = b->ap[c][j][idx];
            float out = -sum + bufout;
            b->ap[c][j][idx] = sum + bufout * 0.5f;
            if (++idx >= len) idx = 0;
            b->rev_idx_a[c][j] = idx;
            sum = out;
        }
        w[c] = sum;
    }
    *wl = w[0]; *wr = w[1];
}

static int key_index(const char *k) {
    for (int i = 0; i < NP; i++) if (!strcmp(k, KEYS[i])) return i;
    return -1;
}

static float parse_makam(const char *v) {
    char *end = NULL;
    double d = strtod(v, &end);
    if (end && end != v) return (float)d;
    for (int i = 0; i < MAKAM_COUNT; i++)
        if (!strcasecmp(v, MAKAM_NAMES[i])) return (float)i;
    return 0.0f;
}

static void set_param(void *inst, const char *k, const char *v) {
    bgl_t *b = inst;
    if (!strcmp(k, "state")) {
        if (strncmp(v, "BGL1", 4)) return;
        memcpy(b->p, DEF, sizeof DEF);         /* missing trailing values (old 18-value chunks) stay default */
        const char *s = v + 4;
        for (int i = 0; i < NP && s && *s; i++) {
            char *end = NULL;
            double d = strtod(s, &end);
            if (end == s) break;
            b->p[i] = (float)d;
            s = strchr(s, ',');
            if (s) s++;
        }
        return;
    }
    int i = key_index(k);
    if (i < 0) return;
    if (i == 18) {
        b->p[i] = parse_makam(v);
    } else if (is_switch(i)) {
        b->p[i] = (v[0] == '1' || !strcasecmp(v, "on") || !strcasecmp(v, "true")) ? 1.0f : 0.0f;
    } else {
        b->p[i] = (float)atof(v);
    }
}

static int get_param(void *inst, const char *k, char *buf, int n) {
    bgl_t *b = inst;
    if (!strcmp(k, "state")) {
        int off = snprintf(buf, n, "BGL1");
        for (int i = 0; i < NP && off < n - 2; i++) off += snprintf(buf + off, n - off, "%s%g", i ? "," : "", (double)b->p[i]);
        return off + 1;
    }
    int i = key_index(k);
    if (i < 0) return 0;
    if (is_switch(i)) return snprintf(buf, n, "%d", b->p[i] >= 0.5f ? 1 : 0);
    return snprintf(buf, n, "%g", (double)b->p[i]);
}

static void render(void *inst, int16_t *out, int frames) {
    bgl_t *b = inst;
    for (int i = 0; i < frames * 2; i++) out[i] = 0;
    float master = (b->p[12] / 0.5f) * BGL_OUTPUT_TRIM; /* display 0..0.5 -> gain, trimmed to the original's level */
    if (master < 0) master = 0;
    double Trel = env_time(b->p[15]);
    double trem_rate = b->p[19];
    double trem_depth = b->p[20];
    if (trem_rate < 0.0) trem_rate = 0.0;
    if (trem_depth < 0.0) trem_depth = 0.0;
    if (trem_depth > 1.0) trem_depth = 1.0;

    for (int vi = 0; vi < MAXV; vi++) {
        voice_t *v = &b->v[vi];
        if (!v->active) continue;
        float g = master * v->velgain;
        double bend_ratio = pow(2.0, ((b->bend - v->bend0) * b->p[13]) / 12.0);
        for (int i = 0; i < frames; i++) {
            if (v->pos >= v->len - 1) { v->active = 0; break; }
            float env;
            if (v->releasing) {
                double dt = v->t - v->t_off;
                if (dt >= Trel) { v->active = 0; break; }
                env = v->env_at_off * (float)(1.0 - dt / Trel);
            } else {
                env = adsr_level(b, v->t);
            }
            if (v->pos >= 0.0) {
                /* tremolo: continuous-phase amplitude pulse (no sample restart, so no click/buzz).
                 * Phase 0 is the full-gain peak; phase 0.5 is the 1 - trem_depth dip; smoothstep between
                 * gives zero slope at both ends. Rate 0 or depth 0 leaves tg at exactly 1. */
                float tg = 1.0f;
                if (trem_rate > 0.0) {
                    double p = fabs(2.0 * v->trem_ph - 1.0);
                    double sm = p * p * (3.0 - 2.0 * p);
                    tg = (float)((1.0 - trem_depth) + trem_depth * sm);
                    v->trem_ph += trem_rate / SR;
                    if (v->trem_ph >= 1.0) v->trem_ph -= 1.0;
                }
                int i0 = (int)v->pos;
                double fr = v->pos - i0;
                double ph = fr * BGL_INTERP_FRAC;
                int ti = (int)ph;
                if (ti >= BGL_INTERP_FRAC) ti = BGL_INTERP_FRAC - 1;
                double alpha = ph - ti;
                const float *w0 = BGL_INTERP_TABLE[ti];
                const float *w1 = BGL_INTERP_TABLE[ti + 1];
                double s = 0.0;
                for (int k = 0; k < 8; k++) {     /* 8-tap Hann-windowed sinc, offsets -3..+4 */
                    int idx = i0 + k - 3;
                    if (idx >= 0 && idx < v->len)
                        s += v->smp[idx] * (w0[k] + (w1[k] - w0[k]) * alpha);
                }
                float y = (float)(s / 32768.0) * g * tg * env;
                int32_t o = out[i * 2] + (int32_t)lrintf(y * 32767.0f);
                if (o > 32767) o = 32767; else if (o < -32768) o = -32768;
                out[i * 2] = (int16_t)o; out[i * 2 + 1] = (int16_t)o;
            }
            v->pos += v->inc * bend_ratio;
            v->t += 1.0 / SR;
        }
    }

    /* optional tone shelves and stereo reverb; both bypassed at their defaults leaves `out` untouched */
    tone_update(b);
    float mix = b->p[21];
    if (mix < 0.0f) mix = 0.0f;
    if (mix > 1.0f) mix = 1.0f;
    if (!b->tone_on && mix <= 0.0f) { b->rev_on = 0; return; }
    if (mix > 0.0f) {
        float size = b->p[22];
        if (size < 0.0f) size = 0.0f;
        if (size > 1.0f) size = 1.0f;
        b->rev_fb = 0.70f + 0.28f * size;
        if (!b->rev_on) { reverb_reset(b); b->rev_on = 1; }
    } else {
        b->rev_on = 0;
    }
    float dryg = 1.0f - mix;
    for (int i = 0; i < frames; i++) {
        float x = out[i * 2] / 32768.0f;
        if (b->tone_on) {
            x = (float)biquad_run(&b->body_f, x);
            x = (float)biquad_run(&b->bright_f, x);
        }
        float l, r;
        if (mix > 0.0f) {
            float wl, wr;
            reverb_sample(b, x, &wl, &wr);
            l = x * dryg + wl * mix;
            r = x * dryg + wr * mix;
        } else {
            l = r = x;
        }
        if (l > 1.0f) l = 1.0f; else if (l < -1.0f) l = -1.0f;
        if (r > 1.0f) r = 1.0f; else if (r < -1.0f) r = -1.0f;
        out[i * 2] = (int16_t)lrintf(l * 32767.0f);
        out[i * 2 + 1] = (int16_t)lrintf(r * 32767.0f);
    }
}

static const mpc_engine_t ENGINE = { create, destroy, midi, set_param, get_param, render, NULL, NULL };
const mpc_engine_t *mpc_engine(void) { return &ENGINE; }
