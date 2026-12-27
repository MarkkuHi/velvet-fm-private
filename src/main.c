/* SPDX-License-Identifier: GPL-3.0-only */
/* VELVET FM for the M-VAVE FM-1, on Foma. Rooms that sound, chords that one key lights, a synth that answers, eight ambient sounds and thirteen dark ones, notes that come back, and a
 * night that listens. engine.h the sound, ambient.h the rooms, pic.h the pictures, night.h the views of the night, scenes.h the places, this file: the panel and the pages.
 * art_data.h and tables.h are made from the web version by tools/assets.py and tools/tables.js. */
#include "fm1.h"
#include "tables.h"
#include "art_data.h"
#include "engine.h"
#include "ambient.h"

static int lead_held;
#include "pic.h"
#include "scenes.h"

/* ---- letters and lines, into the strip */
#define INK rgb(248, 234, 208)
#define HOT rgb(255, 176, 64)
#define GREY rgb(168, 148, 136)
#define NIGHT rgb(16, 10, 13)
static void box(int x, int y, int w, int h, uint16_t c) {
  int i, j, y1 = y + h, x1 = x + w;
  if (y < sy) y = sy;
  if (y1 > sy + STRIP) y1 = sy + STRIP;
  if (x < 0) x = 0;
  if (x1 > 240) x1 = 240;
  for (j = y; j < y1; j++) for (i = x; i < x1; i++) sb[(j - sy) * 240 + i] = c;
}
static void shade(int y0, int y1, int k0, int k1) {  /* towards the dark, k 0..32 */
  int x, y;
  for (y = y0 < sy ? sy : y0; y < y1 && y < sy + STRIP; y++) {
    int k = k0 + (k1 - k0) * (y - y0) / (y1 - y0);
    for (x = 0; x < 240; x++) sb[(y - sy) * 240 + x] = mixc(sb[(y - sy) * 240 + x], 8, 4, 6, k);
  }
}
static void seg(int x0, int y0, int x1, int y1, int w, uint16_t c) {
  int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy), i;
  if ((y0 < y1 ? y1 : y0) + w < sy || (y0 < y1 ? y0 : y1) - w > sy + STRIP) return;
  for (i = 0; i <= n; i++) box(x0 + (n ? dx * i / n : 0), y0 + (n ? dy * i / n : 0), w, w, c);
}
enum { SMALL, MID, LARGE };
static int glyph(int f, int ch, const uint8_t **bits, int *h) {
  static const uint16_t *const AT[3] = {F_S_AT, F_M_AT, F_L_AT};
  static const uint8_t *const ADV[3] = {F_S_ADV, F_M_ADV, F_L_ADV}, *const BITS[3] = {F_S_BITS, F_M_BITS, F_L_BITS}, H_[3] = {F_S_H, F_M_H, F_L_H};
  ch = ch < 32 || ch > 126 ? 0 : ch - 32;
  *bits = BITS[f] + AT[f][ch];
  *h = H_[f];
  return ADV[f][ch];
}
static int width(const char *s, int f) { const uint8_t *b; int h, w = 0; for (; *s; s++) w += glyph(f, (uint8_t)*s, &b, &h); return w; }
static void say_at(const char *s, int x, int y, uint16_t c, int f, int al) {  /* al 0 left, 1 middle, 2 right */
  int32_t r = (c >> 11) << 3, g = (c >> 5 & 63) << 2, bl = (c & 31) << 3;
  if (al) x -= al == 1 ? width(s, f) / 2 : width(s, f);
  for (; *s; s++) {
    const uint8_t *b;
    int h, a = glyph(f, (uint8_t)*s, &b, &h), i, j;
    for (j = y < sy ? sy - y : 0; j < h && y + j < sy + STRIP; j++)
      for (i = 0; i < a + 2; i++) {
        int k = j * (a + 2) + i, v = b[k >> 2] >> ((k & 3) * 2) & 3, X = x + i - 1;
        if (v && (unsigned)X < 240u) { uint16_t *d = &sb[(y + j - sy) * 240 + X]; *d = v == 3 ? c : mixc(*d, r, g, bl, v * 11); }
      }
    x += a;
  }
}
static char *put_s(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *put_n(char *d, int v) { char t[12]; format_int(t, v); return put_s(d, t); }

/* ---- what the player has set */
enum { P_HOME, P_FX, P_ENV, P_LFO, P_EDIT, P_GLO, P_SEQ };
static const uint8_t USED[13] = {0, 1, 2, 3, 4, 5, 6, 9, 10, 11, 13, 14, 15};
static const char *const KEYN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
#define SOUNDS (AMBS + 13)               /* the ambient ones first */
#define VERSION 5
#define OLD_SIZE 3240u                   /* 0.4's memory: the same without the last eight numbers of amb_t */
static struct {
  uint32_t magic, sounds;
  uint8_t cur, way, other, s_level;      /* 0.6, in what was spare: way 0 never chosen, 1 SYNTH, 2 AMBIENT. other: the sound of the other way */
  uint8_t patch[SOUNDS][145], fx[SOUNDS][FX_N];
  amb_t g;
} mem;
static uint8_t patch[156];
static int page, fxp, sqp, opn = 1, oct, arp, cur, dirty;
static uint32_t over, msg_until, now;
static char msg[24];
static void tell(const char *s) { char *d = msg; while (*s && d < msg + 23) *d++ = *s++; *d = 0; msg_until = now + 1400; }
static int carrier(int o);
/* the sound as a lit chord has it: GROW says how it comes, FADE how it goes, and what would die away stays */
static void lit_out(void) {
  int o, j, top = 0;
  for (j = 0; j < 156; j++) lit_patch[j] = patch[j];
  for (o = 0; o < 6; o++) {
    uint8_t *q = lit_patch + o * 21;
    int c = carrier(o), hi = q[4] > q[5] ? q[4] : q[5], up = 66 - G.grow * 48 / 100, dn = 62 - G.fade * 42 / 100;
    if (c && q[0] > top) top = q[0];
    if (c) { if (q[0] > up) q[0] = (uint8_t)up; if (q[3] > dn) q[3] = (uint8_t)dn; q[7] = 0; }
    j = hi - (c ? 9 : 16);
    if (q[6] < j) { q[6] = (uint8_t)j; if (q[2] > 45) q[2] = 45; }
  }
  ans_own = top > 60;
}
static void patch_out(void) { int i; for (i = 0; i < 156; i++) cur_patch[i] = patch[i]; lit_out(); }
static const uint8_t *bank_of(int i) { return i < AMBS ? AMB[i] : BANK[USED[i - AMBS]]; }
static void sound_name(char *d, int i) { const uint8_t *p = bank_of(i); int j, n = 0; for (j = 0; j < 10; j++) { d[j] = (char)p[145 + j]; if (d[j] != ' ') n = j + 1; } d[n] = 0; }
static void load_sound(int i) {
  int j, b = i < AMBS ? 0 : USED[i - AMBS];
  const uint8_t *p = bank_of(i), *f = i < AMBS ? AMB_FX[i] : FX0[b];
  cur = i;
  for (j = 0; j < 156; j++) patch[j] = j < 145 && (mem.sounds >> i & 1) ? mem.patch[i][j] : p[j];
  for (j = 0; j < FX_N; j++) fx[j] = mem.sounds >> i & 1 ? mem.fx[i][j] : f[j];
  fx_vol = i < AMBS ? AMB_VOL[i] : VOL_T[b];
  lit_g = LIT_T[i]; ans_g = ANS_T[i];
  patch_out();
  order(Q_PANIC, 0, 0);
}
static void set_out(void) { fx_dust = synth ? 0 : G.dust; fx_tape = G.tape; fx_space = G.space; fx_bloom = synth ? 0 : G.bloom; }
static void first_set(void) {
  static const amb_t G0 = {36, 50, 50, 50, 0, 45, 35, 100, 1, 12, 20, 45, 50, 50, 9, 0, 4, 50, 45, 50, 70, 60};
  G = G0;
}

static uint8_t dn_mel[128];
static int snap(int k);
/* ---- the notes you play */
static uint8_t key_note[KEY_COUNT];   /* what each key pressed: 0 nothing, else the note */
static uint8_t sounding[128];
static int arpi, arp_on = -1;
static uint32_t arp_t;
static void ton(int k, int v) { if (!sounding[k]) lead_held++; sounding[k] = 1; order(Q_ON, (uint32_t)k, (uint32_t)v); midi_send(0x90, (uint8_t)k, (uint8_t)v); }
static void toff(int k) { if (sounding[k]) lead_held--; sounding[k] = 0; order(Q_OFF, (uint32_t)k, 0); midi_send(0x80, (uint8_t)k, 0); }
static void quiet_all(void) { int k; for (k = 0; k < 128; k++) { if (sounding[k]) toff(k); dn_mel[k] = 0; } arp_on = -1; }

/* THE DRIFT. While PLAY is lit the eight last notes you played are remembered, and each of them comes back by itself, in its own time.
 * No two times go evenly into each other, so the pattern never repeats. REC locks the memory: then you can play over it */
static struct { uint8_t key, vel, left; int32_t period; uint32_t due, end, from; } sl[8];
static int locked;
static int32_t period_of(int i) { static const uint8_t PR[8] = {64, 83, 101, 53, 121, 73, 91, 137}; return (100 - G.rate) * (100 - G.rate) * PR[i] / 64 * 5 / 2 + 2300; }
static void remember(int k, int vel) {
  int i, b = 0;
  if (!playing || locked) return;
  for (i = 0; i < 8; i++) if (sl[i].left && sl[i].key == k) { b = i; goto put; }
  for (i = 0; i < 8; i++) { if (!sl[i].left) { b = i; break; } if ((int32_t)(sl[i].from - sl[b].from) < 0) b = i; }
put:
  sl[b].key = (uint8_t)k; sl[b].vel = (uint8_t)vel; sl[b].left = (uint8_t)(1 + G.memory / 4); sl[b].from = now; sl[b].end = now;
  sl[b].period = period_of(b); sl[b].due = now + (uint32_t)sl[b].period;
}
static void forget(void) { int i; for (i = 0; i < 8; i++) sl[i].left = 0; order(Q_HUSH, 0, 0); }
static void drifting(void) {
  int i;
  if (!playing) return;
  for (i = 0; i < 8; i++) {
    int k, v, len;
    if (!sl[i].left || (int32_t)(now - sl[i].due) < 0) continue;
    k = snap(sl[i].key);                                         /* the scale may have changed since */
    if (random32() % 100u < (uint32_t)G.spread) k += random32() % 3u ? 12 : -12;
    while (k > 103) k -= 12;
    while (k < 29) k += 12;
    if (G.memory < 100) sl[i].left--;
    v = 90 + (int)(random32() % 60u);
    if (sl[i].left < 5) v = v * (sl[i].left + 2) / 7;            /* it fades before it is forgotten */
    sl[i].period = period_of(i);
    len = clampi(sl[i].period * 45 / 100, 900, 9000);
    order(Q_DRIFT, (uint32_t)k | (uint32_t)(len / 100) << 7, (uint32_t)v);
    sl[i].from = now; sl[i].end = now + (uint32_t)len; sl[i].due = now + (uint32_t)sl[i].period + random32() % 400u;
  }
}
#include "touch.h"
/* what is held, as a chord: for the name, the light of the pictures, and the hum of the room */
static void listen(void) {
  static uint32_t was;
  uint32_t m = 0, h = 7u;
  int i, low = -1, best = -99, r = 0;
  uint8_t u[24];
  int nu = all_notes(u), nw = newest();
  for (i = 0; i < 128; i++) if (sounding[i] && i != arp_on) { if (low < 0) low = i; m |= 1u << i % 12; }
  for (i = 0; i < nu; i++) m |= 1u << u[i] % 12;
  if (nw >= 0) low = ch[nw].root;                 /* the hum and the name go by the root of the newest chord */
  if (low < 0 && playing) for (i = 0; i < 8; i++) if (sl[i].left && (low < 0 || sl[i].key < low)) low = sl[i].key;
  if (low >= 0) rm_root = (int8_t)(low % 12);
  MIX(h, m); MIX(h, low);
  if (h == was) return;
  was = h;
  CC.n = 0; CC.id = 0; CC.third = CC.fifth = CC.seventh = CC.ninth = 0;
  if (!m) return;
  for (i = 0; i < 12; i++) if (m >> i & 1) {
    uint32_t q = (m >> i | m << (12 - i)) & 0xFFFu;
    int s = (q & 0x18 ? 4 : 0) + (q >> 7 & 1 ? 3 : q & 0x140 ? 1 : 0) + (q & 0xC00 ? 1 : 0) + (i == low % 12 ? 3 : 0) - (q >> 1 & 1) - (q >> 6 & 1);
    if (s > best) { best = s; r = i; }
  }
  {
    uint32_t q = (m >> r | m << (12 - r)) & 0xFFFu;
    CC.id = (uint16_t)(((r + 7) % 12 + 1) << 12);
    CC.third = q >> 3 & 1 ? 3 : q >> 4 & 1 ? 4 : q >> 5 & 1 ? 5 : 0;
    CC.fifth = q >> 7 & 1 ? 7 : q >> 6 & 1 ? 6 : q >> 8 & 1 ? 8 : 0;
    CC.seventh = q >> 10 & 1 ? 10 : q >> 11 & 1 ? 11 : q >> 9 & 1 ? 9 : 0;
    CC.ninth = q >> 2 & 1 ? 14 : q >> 1 & 1 ? 13 : 0;
  }
  for (i = 0; i < nu && CC.n < 6; i++) CC.ks[CC.n++] = u[i];
  for (i = 0; i < 128 && CC.n < 6; i++) if (sounding[i] && i != arp_on) CC.ks[CC.n++] = (uint8_t)i;
}
static void key_down(int i) { int k = clampi(KEY_FIRST_NOTE + i + oct * 12, 12, 115); key_note[i] = (uint8_t)k; press(k, 95); }
static void key_up(int i) { int k = key_note[i]; key_note[i] = 0; if (k) release(k); }
static void arpeggio(void) {              /* the notes under your fingers, or those of the lit chords an octave up */
  uint8_t L[24];
  int n = 0, i, j, d = 60000 / (G.bpm ? G.bpm : 60);
  if (!arp || (int32_t)(now - arp_t) < 0) return;
  arp_t = now - arp_t > 400u ? now + (uint32_t)d : arp_t + (uint32_t)d;
  if (arp_on >= 0) { toff(arp_on); arp_on = -1; }
  for (i = 0; i < 128 && n < 12; i++) { for (j = 0; j < 128; j++) if (dn_mel[j] && dn_mel[j] == i) { L[n++] = (uint8_t)i; break; } }
  if (!n) { n = all_notes(L); for (i = 0; i < n; i++) L[i] = (uint8_t)(L[i] + 12); for (i = 1; i < n; i++) for (j = i; j > 0 && L[j] < L[j - 1]; j--) { uint8_t x = L[j]; L[j] = L[j - 1]; L[j - 1] = x; } }
  if (!n) { arpi = 0; return; }
  if (arp == 1) i = arpi++ % n;
  else if (arp == 2) i = n - 1 - arpi++ % n;
  else { int m = n > 2 ? 2 * n - 2 : n; i = arpi++ % m; if (i >= n) i = m - i; }
  arp_on = L[i];
  ton(arp_on, 90);
}
/* ---- the four knobs of a page: what they are called, what they say, and what a click does */
static int carrier(int o) { return (ALG_T[patch[134] * 6 + o] & 4) && patch[o * 21 + 16]; }
static int env_get(int j) { int o, m = 0; for (o = 0; o < 6; o++) if (carrier(o) && patch[o * 21 + j] > m) m = patch[o * 21 + j]; return m; }
static void env_turn(int j, int d) { int o; for (o = 0; o < 6; o++) if (carrier(o)) patch[o * 21 + j] = (uint8_t)clampi(patch[o * 21 + j] + d, 0, 99); patch_out(); }
typedef struct { const char *name; char text[12]; int pos; } knob_t;  /* pos 0..100 */
static void pct(knob_t *k, const char *n, int v) { k->name = n; k->pos = v; put_s(put_n(k->text, v), "%"); }
static void num(knob_t *k, const char *n, int v, int max, int off) { k->name = n; k->pos = v * 100 / max; put_n(k->text, v - off); }
static void word(knob_t *k, const char *n, const char *w, int pos) { char b[12]; int i = 0; for (; w[i] && i < 8; i++) b[i] = w[i]; b[i] = 0; k->name = n; k->pos = pos; put_s(k->text, b); }
enum { S_KEYS, S_TOUCH, S_ROOM, S_DRIFT, S_TAPE, S_N };  /* the pages of SEQ */
static void turn8(volatile uint8_t *v, int d, int lo, int hi) { *v = (uint8_t)clampi(*v + d, lo, hi); }
static void knob(int i, int d, knob_t *k) {  /* d clicks, 0 only to look */
  static const char *const FN[12] = {"TONE", "SPACE", "MOTION", "ECHO", "FILTER", "RESO", "REVERB", "SIZE", "DRIVE", "TIME", "ECHO", "CHORUS"};
  static const uint8_t FK[12] = {FX_CUT, FX_REV, FX_CHO, FX_DEL, FX_CUT, FX_RES, FX_REV, FX_SIZE, FX_DIST, FX_TIME, FX_DEL, FX_CHO};
  static const char *const WV[6] = {"TRI", "SAW-", "SAW+", "SQR", "SINE", "RAND"}, *const RN[4] = {"LEVEL", "TONE", "UNREST", "SILENCE"}, *const TN[4] = {"DUST", "TAPE", "SPACE", "BLOOM"};
  int pg = page, b = (6 - opn) * 21, f;
  if (d && (pg == P_ENV || pg == P_LFO || pg == P_EDIT || (pg == P_GLO && i < 3)) && lit_count()) relight_at = (now + 450u) | 1u;  /* a lit chord takes the new sound */
  if (pg == P_HOME || pg == P_FX) {
    f = i + (pg == P_FX ? 4 + 4 * fxp : 0);
    if (d) turn8(&fx[FK[f]], d * 2, 0, 100);
    pct(k, FN[f], fx[FK[f]]);
  } else if (pg == P_ENV) {
    static const char *const EN[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    static const uint8_t EJ[4] = {0, 1, 6, 3};
    if (d) env_turn(EJ[i], i == 2 ? d : -d);
    f = env_get(EJ[i]) * 100 / 99;
    pct(k, EN[i], i == 2 ? f : 100 - f);
  } else if (pg == P_LFO) {
    static const char *const LN[4] = {"SPEED", "VIBRATO", "TREMOLO", "SHAPE"};
    static const uint8_t LJ[4] = {137, 139, 140, 142};
    if (d) { patch[LJ[i]] = (uint8_t)clampi(patch[LJ[i]] + d, 0, i == 3 ? 5 : 99); patch_out(); }
    if (i == 3) word(k, LN[i], WV[patch[142]], patch[142] * 20); else num(k, LN[i], patch[LJ[i]], 99, 0);
  } else if (pg == P_EDIT) {
    static const char *const ON[4] = {"LEVEL", "COARSE", "FINE", "DETUNE"};
    static const uint8_t OJ[4] = {16, 18, 19, 20}, OM[4] = {99, 31, 99, 14};
    if (d) { patch[b + OJ[i]] = (uint8_t)clampi(patch[b + OJ[i]] + d, 0, OM[i]); patch_out(); }
    num(k, ON[i], patch[b + OJ[i]], OM[i], i == 3 ? 7 : 0);
  } else if (pg == P_GLO) {
    if (i == 3) { if (d) turn8(&G.bpm, d, 40, 100); num(k, "TEMPO", G.bpm, 100, 0); k->pos = (G.bpm - 40) * 10 / 6; return; }
    if (i == 2) { if (d) { patch[134] = (uint8_t)((patch[134] + (d > 0 ? 1 : 31)) & 31); patch_out(); } num(k, "ALGO", patch[134], 31, -1); return; }
    f = i ? 144 : 135;
    if (d) { patch[f] = (uint8_t)clampi(patch[f] + d, 0, i ? 48 : 7); patch_out(); }
    num(k, i ? "TRANSP" : "FEEDBACK", patch[f], i ? 48 : 7, i ? 24 : 0);
  } else if (sqp == S_KEYS) {
    static const char *const NN[5] = {"1 NOTE", "2 NOTES", "3 NOTES", "4 NOTES", "5 NOTES"};
    int c = d > 0 ? 1 : d < 0 ? -1 : 0;
    if (i == 0) { if (c) { G.key = (uint8_t)((G.key + c + 12) % 12); retune(); } word(k, "KEY", KEYN[G.key], G.key * 100 / 11); }
    else if (i == 1) { if (c) { G.scale = (uint8_t)clampi(G.scale + c, 0, SCALES - 1); retune(); } word(k, "SCALE", SCN[G.scale], G.scale * 10); }
    else if (i == 2) { if (c) { G.chord = (uint8_t)clampi(G.chord + c, 1, 5); lit_dirty = 1; } word(k, "CHORD", NN[G.chord - 1], G.chord * 20); }
    else { if (d) { turn8(&G.answer, d * 2, 0, 100); if (!G.answer) an.left = an.n = 0; else if (!an.n && newest() >= 0) retune(); } pct(k, "ANSWER", G.answer); if (!G.answer) put_s(k->text, "NEVER"); }
  } else if (sqp == S_TOUCH) {
    static const char *const HN[4] = {"GROW", "FADE", "SWELL", "ROOM"};
    uint8_t *v = i == 0 ? &G.grow : i == 1 ? &G.fade : i == 2 ? &G.swell : &G.wake;
    if (d) { turn8(v, d * 2, 0, 100); if (i < 2) lit_out(); }
    pct(k, HN[i], *v);
  } else if (sqp == S_ROOM) {
    static uint8_t lv;
    uint8_t *v = i == 0 ? &lv : i == 1 ? &G.tone : i == 2 ? &G.unrest : &G.silence;
    lv = LEVEL_NOW;
    if (d) turn8(v, d * 2, 0, 100);
    if (synth) s_level = lv; else G.level = lv;
    pct(k, RN[i], *v);
  } else if (sqp == S_DRIFT) {
    if (i == 3) { if (d) G.tune = d > 0; word(k, "HUM", G.tune ? "FOLLOWS" : "ITS OWN", G.tune * 100); return; }
    { uint8_t *v = i == 0 ? &G.rate : i == 1 ? &G.spread : &G.memory;
      if (d) turn8(v, d * 2, 0, 100);
      pct(k, i == 0 ? "RATE" : i == 1 ? "SPREAD" : "MEMORY", *v);
      if (i == 2 && *v == 100) put_s(k->text, "ALWAYS"); }
  } else {
    uint8_t *v = i == 0 ? &G.dust : i == 1 ? &G.tape : i == 2 ? &G.space : &G.bloom;
    if (d) { turn8(v, d * 2, 0, 100); set_out(); }
    pct(k, TN[i], *v);
  }
}

/* ---- the pages */
static void chord_name(char *d, const chord_t *c) {
  int t = c->third, f = c->fifth, v = c->seventh, n = c->ninth, i;
  uint32_t m = 0, k = 0;
  for (i = 0; i < c->n; i++) if (!(m >> c->ks[i] % 12 & 1)) { m |= 1u << c->ks[i] % 12; k++; }
  if (k < 3 && !(k == 2 && t && t < 5)) {  /* a note, or two that are not yet a chord */
    for (i = 0; i < c->n; i++) if (m >> c->ks[i] % 12 & 1) { m &= ~(1u << c->ks[i] % 12); d = put_s(put_s(d, KEYN[c->ks[i] % 12]), m ? "  " : ""); }
    return;
  }
  d = put_s(d, KEYN[((c->id >> 12) + 4) % 12]);
  if (t == 3 && f == 6) { d = put_s(d, v == 9 ? "dim7" : v == 10 ? "m7b5" : "dim"); return; }
  if (t == 3) d = put_s(d, "m");
  if (v == 9) d = put_s(d, "6"); else if (v) d = put_s(d, v == 11 ? (n == 14 ? "maj9" : "maj7") : n == 14 ? "9" : "7"); else if (n == 14) d = put_s(d, t ? "add9" : "sus2");
  if (n == 13) d = put_s(d, "b9");
  if (f == 8) d = put_s(d, "+"); else if (f == 6) d = put_s(d, "b5");
  if (t == 5) d = put_s(d, "sus4"); else if (!t && n != 14 && f) d = put_s(d, "5");
}
static knob_t kn[4];
static void knobs(int y) {
  int i;
  for (i = 0; i < 4; i++) {
    int x = i * 60 + 30, big_ = width(kn[i].text, MID) < 56;
    say_at(kn[i].name, x, y, GREY, SMALL, 1);
    say_at(kn[i].text, x, y + (big_ ? 13 : 16), INK, big_ ? MID : SMALL, 1);
    box(x - 22, y + 36, 44, 2, rgb(74, 58, 56));
    box(x - 22, y + 36, 44 * kn[i].pos / 100, 2, HOT);
  }
}
static char head_[24], side[24], sound_[24], chord_s[24];
static uint8_t vu[112], vm[112];     /* the last eleven seconds of the room, and where a small sound began */
static int vuw, vuw_seen;
static void room_ear(void) {
  static uint32_t t;
  int32_t v = rm_vu;
  if (now - t < 100u) return;
  t = now; rm_vu = 0;
  v = (int32_t)(root_u((uint32_t)clampi(v, 0, 30000) << 1) * 33u / 128u);   /* the ear hears roots */
  vu[vuw] = (uint8_t)clampi(v, 1, 38); vm[vuw] = ev_room != 0; ev_room = 0;
  vuw = (vuw + 1) % 112;
}
static void page_room(void) {
  const room_t *R = &ROOM[rm_pick];
  int i, h;
  say_at(R->name, 120, 36, INK, MID, 1);
  say_at(R->what, 120, 60, GREY, SMALL, 1);
  say_at(G.lock ? "KEPT WHATEVER THE PICTURE" : "FOLLOWS THE PICTURE", 120, 172, G.lock ? HOT : rgb(120, 104, 98), SMALL, 1);
  if (sy + STRIP < 84 || sy > 164) return;
  for (i = 0; i < 112; i++) {
    int k = (vuw_seen + i) % 112, q = 60 + i * 196 / 112;
    h = vu[k];
    box(8 + i * 2, 124 - h, vm[k] ? 2 : 1, h * 2, vm[k] ? HOT : rgb(214 * q >> 8, 58 * q >> 8, 48 * q >> 8));
  }
}
static void page_drift(void) {
  int i, n = 0;
  for (i = 0; i < 8; i++) n += sl[i].left != 0;
  if (!n) {
    say_at(playing ? "PLAY SOME NOTES" : "PRESS PLAY", 120, 86, GREY, MID, 1);
    say_at(playing ? "THEY COME BACK BY THEMSELVES" : "THEN SOME NOTES", 120, 112, GREY, SMALL, 1);
    return;
  }
  for (i = 0; i < 8; i++) {
    int y = 33 + i * 19, x, on;
    char t[8];
    if (!sl[i].left || y > sy + STRIP || y + 19 < sy) continue;
    on = playing && (int32_t)(sl[i].end - now) > 0 && sl[i].end != sl[i].from;
    put_n(put_s(t, KEYN[sl[i].key % 12]), sl[i].key / 12 - 1);
    say_at(t, 10, y, on ? HOT : INK, SMALL, 0);
    box(44, y + 6, 186, 2, rgb(52, 38, 42));
    box(228, y + 1, 2, 12, rgb(120, 40, 40));
    x = 44 + clampi((int32_t)(now - (sl[i].due - (uint32_t)sl[i].period)) / 10 * 180 / (sl[i].period / 10), 0, 180);
    if (playing) box(x, y + 2, 5, 10, on ? HOT : rgb(201, 120, 90));
  }
  say_at(locked ? "REC: LOCKED" : playing ? "" : "PLAY: GO ON", 232, 30, HOT, SMALL, 2);
}
/* the 27 keys as they lie on the synth, high ones above. Bright: in the scale. Hot: lit. A dot: the synth itself */
static uint8_t kb_lit[27], kb_ans[27];
static void page_keys(void) {
  int i, w = 0, nw = newest();
  char t[40];
  put_s(put_s(put_s(t, KEYN[G.key]), "  "), SCL[G.scale]);
  say_at(t, 120, 31, GREY, SMALL, 1);
  say_at(CC.id ? chord_s : "PRESS A KEY", 120, 52, CC.id ? HOT : INK, CC.id ? LARGE : MID, 1);
  for (i = 0; i < 27; i++) {
    int k = KEY_FIRST_NOTE + i + oct * 12, q = (k + 120) % 12, wh = !(q == 1 || q == 3 || q == 6 || q == 8 || q == 10), x, y;
    uint16_t c = kb_lit[i] ? HOT : in_scale(k) ? rgb(150, 112, 104) : rgb(48, 36, 40);
    x = wh ? 8 + w * 14 : 8 + w * 14 - 7; y = wh ? 129 : 97;
    if (wh) w++;
    box(x + 1, y, 12, 28, c);
    if (kb_ans[i]) box(x + 4, y + 11, 6, 6, INK);
  }
  say_at(MODEN[mode], 9, 172, mode ? HOT : GREY, SMALL, 0);
  say_at(nw < 0 ? "SEL: CHANGE" : "HOLD SEL: ALL OUT", 231, 172, rgb(120, 104, 98), SMALL, 2);
}
static int32_t open_now;
static void page_touch(void) {            /* how a chord comes, swells and goes. The line is where it is now */
  int x1 = 14 + 14 + G.grow * 50 / 100, x2 = x1 + 22, x3 = x2 + 34, x4 = x3 + 30, x5 = 226 - (100 - G.fade) * 34 / 100, y = 112, s = 112 - G.swell * 50 / 100;
  seg(14, 164, x1, y, 3, HOT); seg(x1, y, x2, y, 3, HOT); seg(x2, y, x3, s, 3, HOT); seg(x3, s, x4, y, 3, HOT); seg(x4, y, x4 + 14, y, 3, HOT); seg(x4 + 14, y, x5, 164, 3, HOT);
  box(8, 168, 224, 2, rgb(74, 58, 56));
  if (G.swell && open_now) box(8, 112 - (int)(open_now * G.swell / 100 * 50 / 32768), 224, 1, INK);
  say_at("PRESS", 14, 174, GREY, SMALL, 0); say_at("HOLD", x3 + 1, 174, GREY, SMALL, 1); say_at("PRESS AGAIN", 231, 174, GREY, SMALL, 2);
}
static int8_t apx[7], apy[7];      /* where the six operators stand. x in halves */
static uint8_t edge[12][2], edges, acar;
static int aw, adone[7];
static void aplace(int n, int d, int *x) {
  int i, x0 = *x, any = 0;
  if (adone[n]) return;
  for (i = 0; i < edges; i++)
    if (edge[i][1] == n && !adone[edge[i][0]]) { any = 1; aplace(edge[i][0], d + 1, x); }
  if (!any) { apx[n] = (int8_t)(*x * 2); (*x)++; } else apx[n] = (int8_t)(x0 + *x - 1);
  apy[n] = (int8_t)d;
  adone[n] = 1;
}
static void algo_plan(void) {
  uint8_t busl[2][6], bn[2] = {0, 0};
  const uint8_t *A = &ALG_T[patch[134] * 6];
  int i, j, x = 0;
  edges = 0; acar = 0;
  for (i = 0; i < 6; i++) {
    int n = 6 - i, ib = A[i] >> 4 & 3, ob = A[i] & 3;
    if (ib) for (j = 0; j < bn[ib - 1]; j++) if (edges < 12) { edge[edges][0] = busl[ib - 1][j]; edge[edges][1] = (uint8_t)n; edges++; }
    if (ob) { if (!(A[i] & 4)) bn[ob - 1] = 0; busl[ob - 1][bn[ob - 1]++] = (uint8_t)n; }
  }
  for (i = 1; i < 7; i++) { adone[i] = 0; acar |= (uint8_t)(1u << i); }
  for (i = 0; i < edges; i++) acar &= (uint8_t)~(1u << edge[i][0]);
  for (i = 1; i < 7; i++) if (acar >> i & 1) aplace(i, 0, &x);
  aw = x;
}
static int ax(int n) { int w = 200 / (aw < 1 ? 1 : aw); if (w > 38) w = 38; return 120 + (apx[n] - (aw - 1)) * w / 2; }
static int ay(int n) { return 150 - apy[n] * 31; }
static void page_algo(void) {
  char t[24];
  int i, lo = 999, hi = 0;
  put_n(put_s(t, "ALGORITHM "), patch[134] + 1);
  say_at(t, 9, 30, GREY, SMALL, 0);
  if (page == P_EDIT) say_at(acar >> opn & 1 ? "CARRIER" : "MODULATOR", 231, 30, GREY, SMALL, 2);
  for (i = 0; i < edges; i++) seg(ax(edge[i][0]), ay(edge[i][0]) + 10, ax(edge[i][1]), ay(edge[i][1]) - 10, 2, GREY);
  for (i = 1; i < 7; i++) if (acar >> i & 1) { seg(ax(i), ay(i) + 10, ax(i), 168, 2, GREY); if (ax(i) < lo) lo = ax(i); if (ax(i) > hi) hi = ax(i); }
  seg(lo, 168, hi, 168, 2, GREY);
  for (i = 1; i < 7; i++) {
    int s = page == P_EDIT && i == opn;
    char b[2] = {(char)('0' + i), 0};
    box(ax(i) - 11, ay(i) - 10, 22, 21, s ? HOT : acar >> i & 1 ? rgb(138, 31, 24) : rgb(58, 44, 48));
    say_at(b, ax(i), ay(i) - 9, s ? rgb(26, 12, 6) : INK, MID, 1);
    if (patch[135] && (ALG_T[patch[134] * 6 + 6 - i] & 64)) { box(ax(i) + 11, ay(i) - 6, 6, 2, HOT); box(ax(i) + 15, ay(i) - 6, 2, 13, HOT); box(ax(i) + 11, ay(i) + 5, 6, 2, HOT); }
  }
}
static int16_t wave_[96];
static uint32_t anim;
static void page_other(void) {
  int i;
  if (page == P_ENV) {
    int a = 100 - env_get(0) * 100 / 99, d = 100 - env_get(1) * 100 / 99, s = env_get(6) * 100 / 99, r = 100 - env_get(3) * 100 / 99;
    int x1 = 12 + a * 60 / 100, x2 = x1 + 8 + d * 60 / 100, x4 = 178 + r * 54 / 100, y = 172 - s * 120 / 100;
    seg(12, 172, x1, 52, 3, HOT); seg(x1, 52, x2, y, 3, HOT); seg(x2, y, 172, y, 3, HOT); seg(172, y, x4, 172, 3, HOT);
    box(8, 175, 224, 2, rgb(74, 58, 56));
  } else if (page == P_LFO) {
    int py = 0;
    uint32_t t = anim * (uint32_t)(1288 + 215 * patch[137]) * 1000u;
    for (i = 0; i <= 224; i += 2) {
      uint32_t p = t + (uint32_t)i * 47934902u, q = p >> 16;
      int32_t v = patch[142] == 0 ? (q < 32768u ? (int32_t)q * 2 : 131071 - (int32_t)q * 2) : patch[142] == 1 ? 65535 - (int32_t)q : patch[142] == 2 ? (int32_t)q : patch[142] == 3 ? (q < 32768u ? 65535 : 0) : patch[142] == 4 ? 32768 + sinq(p) : (int32_t)hash((uint32_t)i / 12u);
      int y = 160 - (v * 104 >> 16);
      if (i) seg(6 + i, py, 8 + i, y, 3, HOT);
      py = y;
    }
  } else
    for (i = 1; i < 96; i++) seg((i - 1) * 5 / 2, 110 - clampi(wave_[i - 1] * 115 >> 15, -64, 64), i * 5 / 2, 110 - clampi(wave_[i] * 115 >> 15, -64, 64), 2, HOT);
}
static int overlay;                /* HOME: how clearly the knobs show, 0..32 */
static int lamp_lit(int k) { int j, on = (unsigned)k < 128u && dn_mel[k]; for (j = 0; j < 4; j++) on |= ch[j].on && ch[j].key == k; return on; }
static int lamp_ans(int k) {               /* the synth's own notes, brought in where the keys are */
  int lo = KEY_FIRST_NOTE + oct * 12, a = an.key;
  if (!an.end || (int32_t)(an.end - now) <= 0) return 0;
  while (a > lo + 26) a -= 12;
  while (a < lo) a += 12;
  return a == k;
}
static void frame_begin(void) {
  int i;
  anim = now;
  for (i = 0; i < 4; i++) knob(i, 0, &kn[i]);
  {
    char *d = sound_;
    if (cur < 9) d = put_s(d, "0");
    d = put_s(put_n(d, cur + 1), "  ");
    sound_name(d, cur);
  }
  chord_s[0] = 0;
  if (CC.id) chord_name(chord_s, &CC);
  if (page == P_HOME) {
    picture_begin(now);
    overlay = clampi((int32_t)(over + 2800u - now) * 32 / 500, 0, 32);
  } else {
    static const char *const PN[7] = {"", "FX", "ENV", "LFO", "", "GLO", ""}, *const SN[S_N] = {"THE KEYS", "THE TOUCH", "THE ROOM", "THE DRIFT", "THE TAPE"};
    put_s(head_, page == P_SEQ ? SN[sqp] : sound_);
    if (page == P_EDIT) put_n(put_s(side, "OP "), opn);
    else if (page == P_SEQ) put_n(side, synth ? sqp - S_ROOM + 1 : sqp + 1);
    else put_s(side, PN[page]);
    vuw_seen = vuw;
    open_now = G.swell ? clampi(fx_open * 100 / G.swell, 0, 32768) : 0;
    for (i = 0; i < 27; i++) { int k = KEY_FIRST_NOTE + i + oct * 12; kb_lit[i] = (uint8_t)lamp_lit(k); kb_ans[i] = (uint8_t)lamp_ans(k); }
    if (page == P_EDIT || page == P_GLO) algo_plan();
    if (page == P_FX || (page == P_SEQ && sqp == S_TAPE)) { for (i = 0; i < 96; i++) wave_[i] = scope[i]; }
  }
  scope_n = 0;
}
static uint32_t words_now(void) {  /* which words lie on top of the picture */
  uint32_t h = 3u;
  const char *s;
  int i;
  MIX(h, (int32_t)(msg_until - now) > 0); MIX(h, playing); MIX(h, mode); MIX(h, synth);
  for (s = msg; *s && (int32_t)(msg_until - now) > 0; s++) MIX(h, *s);
  MIX(h, sh.who >= 0 && sh.t > 2000 && sh.t < 7000); MIX(h, sh.who < 0 && sh.t - sh.half_at > 1000 && sh.t < 7000 && !sh.half); MIX(h, walker_named);
  if (overlay) { MIX(h, CC.id); MIX(h, cur); for (i = 0; i < 4; i++) for (s = kn[i].text; *s; s++) MIX(h, *s); }
  return h;
}
#include "intro.h"
static void draw_strip(void) {
  if (in.on) { if (in.open) draw_picture(); else box(0, sy, 240, STRIP, 0); intro_over(); return; }
  if (page == P_HOME) {
    draw_picture();
    if (overlay) {
      shade(0, 46, overlay * 29 / 32, 0);
      shade(168, 200, 0, overlay * 30 / 32);
      shade(200, 240, overlay * 30 / 32, overlay * 31 / 32);
      if (overlay > 12) {
        say_at(sound_, 9, 5, INK, MID, 0);
        say_at(CC.id ? chord_s : playing ? "DRIFT" : synth ? "SYNTH" : mode ? MODEN[mode] : "AMBIENT", 231, 8, HOT, SMALL, 2);
        knobs(198);
      }
    } else if (sh.who >= 0 && sh.t > 2000 && sh.t < 7000) {
      static const char *const WHO[NIGHTS+8] = {STATION_TITLE, LIFT_TITLE, STAGE_TITLE, BEDROOM_TITLE, RABBITS_TITLE, BEN_TITLE, DOROTHY_TITLE, DOUBLE_R_TITLE, RED_ROOM_TITLE, HENRY_TITLE, GORDON_TITLE, ALVIN_TITLE, FRANK_TITLE, DINER_TITLE, FALLS_TITLE, ROOM_TITLE, LIGHTHOUSE_TITLE, LAWN_TITLE, PINES_TITLE, MILL_TITLE, POOL_TITLE};
      say_at(WHO[sh.who], 9, 218, rgb(255, 240, 204), SMALL, 0);
    } else if (sh.who < 0 && sh.t - sh.half_at > 1000 && sh.t < 7000 && !sh.half) {
      say_at(PLACES[sh.place].name, 9, 203, rgb(255, 240, 204), SMALL, 0);
      say_at(PLACES[sh.place].where, 9, 218, rgb(216, 200, 168), SMALL, 0);
    } else if (walker_named) say_at("THE MAN WITH THE CASE", 9, 12, rgb(255, 240, 204), SMALL, 0);
  } else {
    box(0, sy, 240, STRIP, NIGHT);
    box(0, 0, 240, 25, rgb(90, 17, 20));
    say_at(head_, 9, 4, INK, MID, 0);
    say_at(side, 231, 4, HOT, MID, 2);
    if (page == P_SEQ) { if (sqp == S_KEYS) page_keys(); else if (sqp == S_TOUCH) page_touch(); else if (sqp == S_ROOM) page_room(); else if (sqp == S_DRIFT) page_drift(); else page_other(); }
    else if (page == P_EDIT || page == P_GLO) page_algo();
    else page_other();
    knobs(197);
  }
  if ((int32_t)(msg_until - now) > 0) { box(24, 100, 192, 36, rgb(12, 6, 9)); say_at(msg, 120, 108, HOT, MID, 1); }
}

/* ---- the panel */
static int fast(int e) {
  static uint32_t last[ENC_COUNT];
  int d = encoder(e);
  uint32_t el = now - last[e];
  if (!d) return 0;
  last[e] = now;
  return d * (el < 25 ? 4 : el < 60 ? 2 : 1);
}
static void save(void) {
  int i;
  mem.sounds |= 1u << cur;
  for (i = 0; i < 145; i++) mem.patch[cur][i] = patch[i];
  for (i = 0; i < FX_N; i++) mem.fx[cur][i] = fx[i];
  mem.g = G;
  mem.s_level = s_level;
  dirty = 1;
  tell(playing || lead_held || lit_count() ? "SAVES WHEN IT IS QUIET" : "SAVED");
}
static void select_turn(int d) {
  if (page == P_SEQ && sqp == S_ROOM) {  /* only the sound of the room. Round once more and it follows the picture again */
    G.lock = (uint8_t)((G.lock + d + 2 * (ROOMS + 1)) % (ROOMS + 1));
    return;
  }
  {  /* the night, then the eight places */
    int n = sh.who >= 0 ? sh.who : NIGHTS + sh.place;
    n = (n + d % (NIGHTS + 8) + NIGHTS + 8) % (NIGHTS + 8);
    if (n < NIGHTS) go_who(n); else go_place(n - NIGHTS, sh.walker);
    page = P_HOME; over = now - 3000u;
  }
}
/* ---- SYNTH and AMBIENT. HOME held goes from one to the other. Each keeps its own sound, and the synth wakes up in the one that was last */
static int amb_mode, other;
static void go_way(int s) {
  int was = cur;
  all_out(); quiet_all(); an.left = an.n = an.room = 0;
  playing = 0; order(Q_HUSH, 0, 0);
  if (s && !synth) { amb_mode = mode; mode = M_MELODY; } else if (!s && synth) mode = amb_mode;
  synth = (uint8_t)s;
  load_sound(other); other = was;
  set_out();
  page = P_HOME; over = now;
  mem.way = s ? 1 : 2; dirty = 1;
  tell(s ? "SYNTH" : "AMBIENT");
}
static void buttons_(void) {
  static uint32_t held_save, held_rec, held_sel, held_home;
  if (buttons()) touched();
  int b = 0;
  if (button_pressed(BTN_OCT_DOWN) || button_pressed(BTN_OCT_UP)) {
    char t[16];
    oct = clampi(oct + button_pressed(BTN_OCT_UP) - button_pressed(BTN_OCT_DOWN), -3, 3);
    put_n(put_s(t, "OCTAVE "), oct); tell(t);
  }
  if (button_pressed(BTN_FX)) { if (page == P_FX) fxp ^= 1; page = P_FX; }
  if (button_pressed(BTN_ENV)) page = P_ENV;
  if (button_pressed(BTN_LFO)) page = P_LFO;
  if (button_pressed(BTN_EDIT)) { if (page == P_EDIT) opn = opn % 6 + 1; page = P_EDIT; }
  if (button_pressed(BTN_GLO)) page = P_GLO;
  if (button_pressed(BTN_HOME)) held_home = now | 1u;
  if (held_home && (int32_t)(now - held_home) > 800) { held_home = 0; go_way(!synth); }
  if (button_released(BTN_HOME) && held_home) { held_home = 0; if (page == P_HOME && (int32_t)(now - over) > 2800) go_next(); page = P_HOME; over = now; }
  if (button_pressed(BTN_SEQ)) { if (page == P_SEQ) sqp = (sqp + 1) % S_N; if (synth && sqp != S_DRIFT) sqp = S_ROOM; page = P_SEQ; }
  if (button_pressed(BTN_SEL)) held_sel = now | 1u;
  if (held_sel && now - held_sel > 800u && (int32_t)(now - held_sel) > 0) { held_sel = 0; all_out(); quiet_all(); an.left = an.n = an.room = 0; tell("ALL OUT"); }
  if (button_released(BTN_SEL) && held_sel) { held_sel = 0; if (synth) tell("HOLD HOME: AMBIENT"); else { mode = (mode + 1) % 3; quiet_all(); tell(MODEN[mode]); } }
  if (button_pressed(BTN_ARP)) {
    static const char *const AN[4] = {"ARP OFF", "ARP UP", "ARP DOWN", "ARP BACK + FORTH"};
    arp = (arp + 1) & 3;
    if (arp_on >= 0) { toff(arp_on); arp_on = -1; }
    arp_t = now;
    if (arp) { for (b = 0; b < 128; b++) if (dn_mel[b] && sounding[dn_mel[b]]) toff(dn_mel[b]); }
    tell(AN[arp]);
  }
  if (button_pressed(BTN_PLAY)) {
    int n = 0;
    playing = !playing;
    if (playing) {
      for (b = 0; b < 128; b++) if (sounding[b]) remember(b, 95);
      for (b = 0; b < 4; b++) if (ch[b].on && ch[b].n) { remember(ch[b].ks[0], 95); remember(ch[b].ks[ch[b].n - 1], 80); }
      for (b = 0; b < 8; b++) if (sl[b].left) { n++; if ((int32_t)(sl[b].due - now) < 300) sl[b].due = now + 300u + (uint32_t)b * 700u; }
      tell(n ? "DRIFT ON" : "DRIFT: PLAY NOTES");
    } else { order(Q_HUSH, 0, 0); tell("DRIFT OFF"); }
  }
  if (button_pressed(BTN_SAVE)) held_save = now | 1u;
  if (held_save && (int32_t)(now - held_save) > 800) {
    held_save = 0;
    mem.sounds &= ~(1u << cur);
    first_set(); mem.g = G; mem.s_level = s_level = 0; set_out(); load_sound(cur); relight_at = now | 1u; retune(); dirty = 1;
    tell("ORIGINALS BACK");
  }
  if (button_released(BTN_SAVE) && held_save) { held_save = 0; save(); }
  if (button_pressed(BTN_REC)) held_rec = now | 1u;
  if (held_rec && (int32_t)(now - held_rec) > 800) {
    held_rec = 0;
    forget();
    locked = 0;
    tell("FORGOTTEN");
  }
  if (button_released(BTN_REC) && held_rec) { held_rec = 0; locked = !locked; tell(locked ? "MEMORY LOCKED" : "MEMORY OPEN"); }
}
static void lamps_(void) {
  int i, j;
  for (i = 0; i < KEY_COUNT; i++) {
    int k = KEY_FIRST_NOTE + i + oct * 12, on = lamp_lit(k) | lamp_ans(k) | ((unsigned)k < 128u && sounding[k]);
    if (playing) for (j = 0; j < 8; j++) on |= sl[j].left && sl[j].key == k && (int32_t)(sl[j].end - now) > 0 && sl[j].end != sl[j].from;
    led_key(i, on);
  }
  led_button(BTN_FX, page == P_FX); led_button(BTN_ENV, page == P_ENV); led_button(BTN_LFO, page == P_LFO); led_button(BTN_EDIT, page == P_EDIT);
  led_button(BTN_GLO, page == P_GLO); led_button(BTN_HOME, page == P_HOME); led_button(BTN_SEQ, page == P_SEQ); led_button(BTN_SEL, !synth && (mode == M_STACK || (mode == M_MELODY && now % 900u < 450u)));
  led_button(BTN_ARP, arp != 0); led_button(BTN_REC, locked); led_button(BTN_PLAY, playing);
  led_button(BTN_OCT_DOWN, oct < 0); led_button(BTN_OCT_UP, oct > 0); led_button(BTN_SAVE, dirty);
}

void setup(void) {
  int fresh = 0;
  now = millis();
  if (!settings_load(&mem, OLD_SIZE) && mem.magic == 0x56464D00u + 4) {  /* what he saved in 0.4 is kept */
    amb_t was = mem.g;
    first_set();
    was.key = G.key; was.scale = G.scale; was.chord = G.chord; was.answer = G.answer; was.grow = G.grow; was.fade = G.fade; was.swell = G.swell; was.wake = G.wake;
    mem.g = was;
    mem.magic = 0x56464D00u + VERSION;
  } else if (settings_load(&mem, sizeof mem) || mem.magic != 0x56464D00u + VERSION) {
    uint8_t *p = (uint8_t *)&mem;
    uint32_t i;
    for (i = 0; i < sizeof mem; i++) p[i] = 0;
    mem.magic = 0x56464D00u + VERSION;
    fresh = 1;
  }
  fx_init();
  if (fresh) { first_set(); mem.g = G; } else G = mem.g;
  G.key %= 12; G.scale %= SCALES; G.chord = (uint8_t)clampi(G.chord, 1, 5);
  cur = mem.cur < SOUNDS ? mem.cur : 0;
  if (mem.way != 1 && mem.way != 2) {      /* never chosen: he wakes up as a synth, with the first of the thirteen */
    mem.way = 1; mem.s_level = 0;
    other = cur < AMBS ? cur : 0;
    if (cur < AMBS) cur = AMBS;
  } else other = mem.other < SOUNDS ? mem.other : mem.way == 1 ? 0 : AMBS;
  synth = mem.way == 1; s_level = mem.s_level > 100 ? 0 : mem.s_level;
  if (synth) mode = M_MELODY;
  set_out();
  load_sound(cur);
  go_who(0);
  over = now;
  intro_start(now);
  led_backlight(1);
  clear(0);
}

void loop(void) {
  static int strip = 10;
  static uint32_t next, begun, words, rowsum[240], raw[10], when[10], quiet_since;
  int i, d;
  uint8_t st, a, b;
  now = millis();
  buttons_();
  for (i = 0; i < KEY_COUNT; i++) {
    if (key_pressed(i)) { key_up(i); key_down(i); }
    if (key_released(i)) key_up(i);
  }
  while (midi_read(&st, &a, &b)) {
    if ((st & 0xF0) == 0x90 && b) press(a & 127, b);
    else if ((st & 0xF0) == 0x80 || (st & 0xF0) == 0x90) release(a & 127);
    else if ((st & 0xF0) == 0xD0 || ((st & 0xF0) == 0xB0 && a == 1)) { bend_ = (st & 0xF0) == 0xD0 ? a : b; touched(); }  /* aftertouch, mod wheel: every chord swells */
  }
  lit_run();
  answering();
  arpeggio();
  drifting();
  listen();
  if (fingers > 0) touched();
  hands = touch_t && now - touch_t < CALM;
  rm_pick = (uint8_t)(G.lock ? G.lock - 1 : sh.who < 0 ? 0 : sh.who);
  room_ear();
  if ((d = encoder(ENC_SELECT))) touched(), select_turn(d % (NIGHTS + 8));
  if ((d = encoder(ENC_PRESETS))) {
    quiet_all(); load_sound((cur + d % SOUNDS + SOUNDS) % SOUNDS); page = P_HOME; over = now; touched();
    if (lit_count()) relight_at = (now + 250u) | 1u;       /* the chord goes on in the new sound */
  }
  if ((page != P_EDIT && page != P_GLO) && (d = encoder(ENC_ALGORITHM))) {  /* always at hand: the room, up and down */
    char t[16];
    touched();
    uint8_t lv = LEVEL_NOW;
    turn8(&lv, d * 5, 0, 100);
    if (synth) s_level = lv; else G.level = lv;
    put_s(put_n(put_s(t, "ROOM "), lv), "%"); tell(t);
  }
  if ((page == P_EDIT || page == P_GLO) && (d = encoder(ENC_ALGORITHM))) { patch[134] = (uint8_t)((patch[134] + (d > 0 ? 1 : 31)) & 31); patch_out(); page = P_GLO; touched(); if (lit_count()) relight_at = (now + 450u) | 1u; }
  for (i = 0; i < 4; i++) if ((d = fast(ENC_KNOB1 + i))) { knob(i, d, &kn[i]); over = now; touched(); }
  lamps_();
  /* what SAVE kept goes to the flash when nothing sounds: writing stops the sound for a moment */
  if (playing || lead_held || lit_count() || se.lv > 400) quiet_since = now;
  rm_mute = dirty && now - quiet_since > 700u;             /* the room goes down for it, and comes back */
  if (rm_mute && !rm.fade) { mem.cur = (uint8_t)cur; mem.other = (uint8_t)other; settings_save(&mem, sizeof mem); dirty = 0; rm_mute = 0; }
  if (in.on && (touch_t || buttons() || now - in.t0 > IN_END)) {  /* over, or somebody wants to play */
    if (now - in.t0 <= IN_END) in_snd = 2;
    if (!in.open) sh.t0 = now;
    in.on = 0; over = now; strip = 10;
    for (i = 0; i < 10; i++) drawn[i] = 0;
  }
  /* the picture. Only strips where something has changed are drawn, and only the rows that differ are sent: a row takes 0.33 ms */
  if ((int32_t)(now - next) < 0) return;
  if (strip == 10) {
    if (now - begun < 33u) return;  /* thirty a second at most */
    begun = now;
    strip = 0;
    if (in.on) {
      intro_clock(now);
      if (!in.open && in.t >= IN_OPEN) { in.open = 1; sh.t0 = now; }   /* the first view begins as the curtain moves */
    }
    if (!in.on || in.open) frame_begin();
    words = words_now();
    if (page == P_HOME && vw.kind == 2) {  /* the slow things take turns: the hour one strip at a time, the rain a third of them */
      for (i = 0; i < 10; i++) {
        if (sig[i] != raw[i] || (uint32_t)i == picn % 10u) bg_seen[i] = sum_bg;
        if (vw.rain && (sig[i] != raw[i] || (picn + (uint32_t)i * 7u) % 5u == 0)) rain_t[i] = now;
      }
      add_up();
      for (i = 0; i < 10; i++) raw[i] = sig[i];
    }
  }
  if (page == P_HOME && !in.on) {
    for (; strip < 10; strip++) { uint32_t h = sig[strip]; MIX(h, words); MIX(h, overlay && (strip < 2 || strip > 6) ? overlay + 1 : 0); if (h != drawn[strip] && !(vw.kind == 2 && vw.wet && !hot[strip] && now - when[strip] < 150u)) { drawn[strip] = h; when[strip] = now; break; } }
    if (strip == 10) return;
  } else drawn[strip] = 0;
  sy = strip * STRIP;
  draw_strip();
  {
    int y, x, y0 = 99, y1 = -1;
    for (y = 0; y < STRIP; y++) {
      const uint16_t *d = sb + y * 240;
      uint32_t h = 2166136261u;
      for (x = 0; x < 240; x += 2) h = (h ^ ((uint32_t)d[x] << 16 | d[x + 1])) * 16777619u;
      h ^= h >> 15;
      if (h == rowsum[sy + y]) continue;
      rowsum[sy + y] = h;
      if (y0 > y) y0 = y;
      y1 = y;
      for (x = 0; x < 240; x++) pixel(x, sy + y, d[x]);
    }
    next = now + 2u + (y1 >= 0 ? (uint32_t)(y1 - y0 + 1) / 3u : 0u);
  }
  strip++;
}
