/* THE ROOMS: a background for every view, made here and now from noise, hum and small far sounds. Nothing is recorded.
 * It runs in audio(), 64 frames at a time, and adds to room_l / room_r (Q15) and sendb (Q17).
 * And the clockwork that lets notes come back by themselves (Q_DRIFT). band.h, the groovebox, is still there but is no longer called. */
#include "ambient_sounds.h"

typedef struct { uint16_t id; uint8_t n, bass, ks[6], third, fifth, seventh, ninth; } chord_t;
static chord_t CC;           /* what is held now, as a chord: id 0 none */
typedef struct {
  uint8_t level, tone, unrest, silence, lock;   /* the room. lock: 0 it follows the picture, else 1 + the room */
  uint8_t rate, spread, memory, tune;           /* the drift. tune: the hum follows your lowest note */
  uint8_t dust, tape, space, bloom, bpm;
  uint8_t key, scale, chord, answer;            /* 0.5, the keys */
  uint8_t grow, fade, swell, wake;              /* 0.5, the touch. New ones last: 0.4's memory is read too */
} amb_t;
static amb_t G;
/* 0.6, two ways of being. AMBIENT is all of the above. SYNTH: a key is a note, no answers, no dust, no bloom, and the room has a level of its own, silent from the start */
static volatile uint8_t synth, s_level;
#define LEVEL_NOW (synth ? s_level : G.level)
static volatile int32_t pic_q = -1;      /* 0.5.1: a picture that keeps its own time (The Bedroom): how far it has come, ms. -1: none does */
static volatile uint8_t playing, hands, rm_pick, rm_mute, ev_hit, ev_kick, ev_key, ev_room;
static volatile int8_t rm_root = -1;            /* the pitch class to hum in, -1 its own */
static volatile uint32_t melody_step;
static volatile int32_t rm_vu;

/* ---- the small sounds */
enum { E_NONE, E_DRIP, E_CLANG, E_TRAIN, E_FOG, E_SPARK, E_OWL, E_DING, E_CREAK, E_CAR, E_TINK, E_CRICKET, E_THUD, E_WHISTLE, E_SWELL, E_BREATH, E_POWER, E_THUNDER, E_STEPS, E_SPRINK, E_CHOIR, E_BUBBLE, E_WOOD };
typedef struct {
  uint8_t note; int8_t glide;                   /* where it starts, how many semitones it slides */
  uint16_t ratio; uint8_t fm, nois, q;          /* second oscillator, Q8. fm 0..99. noise 0..100 of it, how narrow */
  uint16_t att, dec;                            /* ms: up, and down to a third */
  uint8_t level, rep; uint16_t gap;             /* how many in a row, ms between */
  uint8_t tuned, send;                          /* follows the root. reverb 0..100 */
} snd_t;
static const snd_t SND[] = {
  {0},
  /* DRIP    */ {84, 7, 256, 0, 0, 2, 2, 38, 34, 1, 0, 0, 90},
  /* CLANG   */ {50, 0, 707, 62, 6, 4, 4, 900, 26, 1, 0, 0, 100},
  /* TRAIN   */ {63, -1, 304, 0, 8, 6, 420, 700, 20, 2, 1500, 1, 100},
  /* FOG     */ {38, -1, 512, 46, 5, 4, 380, 900, 60, 1, 0, 1, 80},
  /* SPARK   */ {104, -9, 480, 70, 80, 2, 1, 9, 30, 5, 46, 0, 40},
  /* OWL     */ {66, -1, 512, 5, 6, 8, 60, 120, 24, 3, 420, 0, 95},
  /* DING    */ {81, 0, 896, 26, 0, 2, 3, 800, 17, 1, 0, 1, 90},
  /* CREAK   */ {43, 5, 397, 88, 14, 6, 160, 200, 17, 2, 520, 0, 80},
  /* CAR     */ {72, -7, 256, 0, 100, 2, 2300, 1100, 34, 1, 0, 0, 50},
  /* TINK    */ {98, 0, 690, 30, 0, 2, 1, 90, 12, 2, 130, 0, 90},
  /* CRICKET */ {107, 0, 258, 18, 0, 2, 7, 11, 13, 7, 52, 0, 25},
  /* THUD    */ {40, -14, 256, 10, 20, 2, 6, 120, 80, 1, 0, 0, 80},
  /* WHISTLE */ {95, 2, 257, 4, 0, 2, 700, 350, 9, 1, 0, 0, 60},
  /* SWELL   */ {57, 5, 384, 30, 45, 3, 2400, 40, 38, 1, 0, 1, 70},
  /* BREATH  */ {79, 4, 256, 0, 100, 3, 700, 450, 34, 2, 2100, 0, 45},
  /* POWER   */ {47, -24, 512, 80, 10, 2, 20, 700, 40, 1, 0, 0, 60},
  /* THUNDER */ {33, -9, 300, 40, 88, 2, 500, 1500, 90, 1, 0, 0, 70},
  /* STEPS   */ {52, -8, 256, 20, 60, 3, 3, 30, 40, 5, 640, 0, 70},
  /* SPRINK  */ {103, -3, 256, 0, 100, 2, 4, 22, 24, 8, 118, 0, 30},
  /* CHOIR   */ {69, 0, 384, 3, 12, 9, 1500, 1300, 16, 1, 0, 1, 100},
  /* BUBBLE  */ {72, 9, 256, 0, 0, 2, 6, 26, 22, 4, 92, 0, 60},
  /* WOOD    */ {60, -3, 371, 30, 30, 3, 1, 34, 36, 1, 0, 0, 90},
};

/* ---- the rooms, in the order of SELECT */
enum { STILL, SWELL, PULSE, THROB, BREATHE, FLUTTER, SAWING, WANDER };                 /* how the second noise moves */
enum { H_FIFTH, H_BUZZ, H_BEAT, H_MINOR, H_WHINE, H_METAL };
static const uint16_t HR[6][4] = {{1024, 1027, 1536, 2053}, {2048, 4096, 6147, 10240}, {1024, 1040, 2060, 3070}, {1024, 1027, 1218, 2436}, {1024, 1030, 8192, 8225}, {1024, 1036, 2826, 5530}};
static const uint8_t HL[6][4] = {{50, 46, 26, 18}, {52, 40, 22, 15}, {48, 46, 24, 14}, {46, 40, 26, 9}, {56, 50, 5, 5}, {52, 46, 15, 8}};
typedef struct {
  const char *name, *what;
  uint8_t al, an, ad, ap;       /* the wide noise: level, how bright (a note), how far it moves, how slowly (tenths of a second) */
  uint8_t bl, bn, bq, bs, bp;   /* the narrow noise: level, where, how narrow, how it moves, how slowly */
  uint8_t hl, hn, ht;           /* the hum: level, note, kind */
  uint8_t e1, e2, gap;          /* two small sounds, and seconds between them */
  uint8_t om, at;               /* what the silence brings, and when (tenths) */
  uint8_t trim;
} room_t;
#define ROOMS 21
static const room_t ROOM[ROOMS] = {
  {"THE STATION", "NEON  CRICKETS  FAR CARS", 40, 52, 8, 90, 14, 92, 5, FLUTTER, 6, 62, 37, H_BUZZ, E_CRICKET, E_CAR, 7, E_POWER, 16, 71},
  {"THE LIFT", "MOTOR  CABLES  A BELL", 40, 58, 4, 60, 30, 58, 9, THROB, 9, 56, 38, H_METAL, E_CREAK, E_DING, 11, E_CREAK, 23, 110},
  {"THE STAGE", "EMPTY SEATS  A WARM AMPLIFIER", 34, 64, 6, 120, 16, 86, 3, SWELL, 80, 52, 38, H_FIFTH, E_CHOIR, E_WOOD, 12, E_SWELL, 50, 105},
  {"THE BEDROOM", "WIND OUTSIDE  A SLOW HEART", 38, 47, 9, 110, 40, 38, 4, THROB, 13, 44, 41, H_MINOR, E_WOOD, E_CREAK, 14, E_BREATH, 60, 105},
  {"RABBITS", "RAIN  A SHIP OR A TRAIN", 44, 84, 5, 70, 34, 66, 2, SWELL, 110, 46, 34, H_MINOR, E_TRAIN, E_THUNDER, 13, E_THUNDER, 94, 50},
  {"BEN", "TAPE HISS  MUSIC NEXT DOOR", 22, 96, 2, 90, 50, 44, 6, THROB, 11, 50, 37, H_FIFTH, E_TINK, E_WOOD, 9, E_POWER, 32, 105},
  {"DOROTHY", "PIPES  A FLAME  DRIPS", 46, 50, 12, 24, 32, 63, 12, WANDER, 40, 46, 35, H_BEAT, E_DRIP, E_CLANG, 6, E_SWELL, 27, 82},
  {"DOUBLE R", "FRIDGE  COFFEE  CUPS", 26, 57, 4, 60, 18, 80, 3, STILL, 50, 60, 38, H_BUZZ, E_TINK, E_BUBBLE, 5, E_CAR, 40, 66},
  {"RED ROOM", "SLOW BREATH  A BAD WIRE", 44, 50, 7, 140, 44, 69, 7, BREATHE, 62, 58, 33, H_BEAT, E_SPARK, E_SWELL, 9, E_POWER, 25, 100},
  {"HENRY", "STEAM  FACTORIES  A RADIATOR", 52, 47, 8, 80, 34, 97, 3, SWELL, 47, 52, 33, H_METAL, E_CLANG, E_THUD, 7, E_CHOIR, 26, 85},
  {"GORDON", "AN OFFICE FAN  A HEARING AID", 34, 62, 3, 60, 38, 72, 4, FLUTTER, 2, 48, 41, H_WHINE, E_WHISTLE, E_SPARK, 8, E_SPARK, 25, 84},
  {"ALVIN", "CORN  CRICKETS  A SMALL ENGINE", 36, 78, 9, 85, 42, 50, 6, PULSE, 2, 34, 43, H_FIFTH, E_CRICKET, E_CRICKET, 4, E_CHOIR, 34, 58},
  {"FRANK", "GAS  BREATH  RED LIGHT", 46, 47, 6, 100, 52, 88, 3, BREATHE, 38, 58, 34, H_MINOR, E_THUD, E_CLANG, 11, E_BREATH, 23, 66},
  {"THE DINER", "RAIN ON GLASS  A NEON SIGN", 40, 88, 3, 100, 22, 60, 2, STILL, 50, 56, 38, H_BUZZ, E_TINK, E_CAR, 8, E_POWER, 26, 46},
  {"THE FALLS", "A LOT OF WATER  THE HOTEL", 74, 62, 4, 130, 50, 40, 2, SWELL, 90, 30, 35, H_FIFTH, E_CHOIR, E_THUNDER, 16, E_SWELL, 46, 56},
  {"THE ROOM", "A TV WITH NO CHANNEL  THE ROAD", 30, 100, 2, 60, 34, 52, 2, SWELL, 65, 54, 38, H_WHINE, E_CAR, E_SPARK, 10, E_SWELL, 118, 62},
  {"THE LIGHTHOUSE", "WAVES  FOG", 48, 56, 14, 78, 46, 78, 2, BREATHE, 91, 34, 36, H_FIFTH, E_FOG, E_FOG, 13, E_FOG, 30, 64},
  {"THE LAWN", "UNDER THE GRASS  A SPRINKLER", 34, 54, 12, 34, 44, 90, 9, WANDER, 7, 48, 37, H_BEAT, E_SPRINK, E_CRICKET, 5, E_THUD, 21, 60},
  {"THE PINES", "WIND  AN OWL  WOOD", 60, 60, 13, 97, 40, 67, 8, WANDER, 58, 36, 40, H_MINOR, E_OWL, E_CREAK, 10, E_STEPS, 40, 69},
  {"THE MILL", "SAWS  STEAM  IRON", 50, 50, 5, 60, 48, 85, 8, SAWING, 34, 54, 34, H_METAL, E_CLANG, E_THUD, 5, E_POWER, 20, 57},
  {"THE POOL", "A PUMP  WATER  THE SIGN", 34, 45, 4, 50, 26, 70, 5, SWELL, 23, 54, 40, H_BUZZ, E_BUBBLE, E_CRICKET, 5, E_POWER, 37, 66},
};

typedef struct { uint8_t on, y, rep, pan; int32_t t, e, wait, lo, bd; uint32_t p, m; int32_t n8, g; } evs_t;
static evs_t es[3];
static struct {
  int cur; uint8_t omen;
  int32_t fade, gain, swell, quiet, tone, tune, unrest, wander, wto, flick, next, a0, b0, vu;
  int32_t s[8]; uint32_t la, lb, ph[6];
} rm;
static uint32_t root_u(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static uint32_t inc8(int32_t n8) {               /* a note in 256ths of a semitone, to a step of phase */
  int32_t n; uint32_t a;
  n8 = clampi(n8, 0, 126 * 256);
  n = n8 >> 8; a = note_inc(n);
  return a + ((note_inc(n + 1) - a) >> 8) * (uint32_t)(n8 & 255);
}
static int32_t fc8(int32_t n8) { return clampi((int32_t)((inc8(n8) >> 14) * 804u >> 10), 40, 27000); }  /* the same for the filters, Q15 */
static void ev_start(int y, int rep) {
  int i;
  evs_t *e = &es[0];
  for (i = 0; i < 3; i++) if (!es[i].on) { e = &es[i]; break; }
  if (i == 3) return;
  if (y == E_NONE) return;
  e->on = 1; e->y = (uint8_t)y; e->rep = (uint8_t)rep; e->pan = (uint8_t)(24 + rndi(80)); e->t = 0; e->e = 0; e->wait = 0; e->lo = e->bd = 0;
  e->g = 20000 + rndi(12768); e->p = e->m = 0;
  e->n8 = SND[y].note * 256 + (SND[y].tuned ? rm.tune : rndi(700) - 350);
  ev_room = 255;
}
static void ev_block(evs_t *e, int32_t g) {
  const snd_t *S = &SND[e->y];
  int32_t e0 = e->e, e1, at = S->att * 441 / 10, i, n8, f, q = 65536 / S->q, amp, gl, gr, de, k, nl = S->nois * 328, tl = 32768 - nl / 2, comp, sd = S->send * 328;
  uint32_t ip, im;
  if (e->wait > 0) { e->wait -= N; return; }
  if (e->t < at) e1 = e->t + N >= at ? 32768 : (int32_t)((uint32_t)(e->t + N) * 128u / (uint32_t)((at >> 8) + 1));
  else e1 = e0 - mulq(e0, clampi(47554 / S->dec, 8, 30000), 15) - 1;
  if (e1 > 32768) e1 = 32768;
  if (e1 < 0) e1 = 0;
  e->t += N; e->e = e1;
  k = clampi(e->t / 44 * 256 / (S->att + S->dec), 0, 256);
  n8 = e->n8 + S->glide * k;
  ip = inc8(n8); im = (uint32_t)(((uint64_t)ip * S->ratio) >> 8);
  f = fc8(n8); comp = (int32_t)(root_u((uint32_t)(33554432 / f)) << 5);
  comp = mulq(comp, (int32_t)root_u((uint32_t)q << 15), 15);
  amp = mulq(mulq(g, e->g, 15), S->level * 328, 15);
  gl = mulq(amp, (int32_t)root_u((uint32_t)(128 - e->pan) << 23), 15); gr = mulq(amp, (int32_t)root_u((uint32_t)e->pan << 23), 15);
  de = (e1 - e0) / N;
  for (i = 0; i < N; i++) {
    int32_t m = sinq(e->m), x, y = 0;
    e0 += de;
    if (S->fm) x = sinq(e->p + (uint32_t)(m * (e0 >> 7)) * (uint32_t)(S->fm * 7)); else x = S->ratio == 256 ? sinq(e->p) : (sinq(e->p) + m) >> 1;
    if (nl) {
      int32_t h = ((int32_t)(rnd() >> 16) - 32768) * 16 - e->lo - mulq(q, e->bd, 15);
      e->bd += mulq(f, h, 15); e->lo += mulq(f, e->bd, 15);
      y = mulq(e->bd >> 4, comp, 10);
    }
    x = mulq(mulq(x, tl, 15) + mulq(y, nl, 15), e0, 15);
    e->p += ip; e->m += im;
    room_l[i] += mulq(x, gl, 15); room_r[i] += mulq(x, gr, 15);
    sendb[i] += mulq(mulq(x, amp, 15), sd, 13);
  }
  if (e->t > at && e1 < 30) {
    e->on = 0;
    if (e->rep > 1) {                              /* once more: drops never fall quite in time, a sprinkler does */
      e->on = 1; e->rep--; e->wait = S->gap * 441 / 10 + (e->y == E_SPRINK || e->y == E_CRICKET ? 0 : rndi(S->gap * 9)); e->t = 0; e->e = 0; e->p = e->m = 0;
      if (e->y == E_TRAIN) e->n8 -= 256; else if (!S->tuned && e->y != E_CRICKET && e->y != E_SPRINK && e->y != E_OWL) e->n8 += rndi(500) - 250;
    }
  }
}
static int32_t move_of(int s, uint32_t p) {        /* 0..32768 */
  int32_t x = (int32_t)(p >> 17), v;
  switch (s) {
    case SWELL: return 9000 + ((sinq(p) + 32768) * 23 >> 6);
    case PULSE: return x < 3000 ? 14000 + x * 6 : 32768 - (x - 3000) * 19 / 30;
    case THROB: v = x < 1200 ? x * 27 : x < 6000 ? 32768 - (x - 1200) * 27 / 4 : x < 9000 ? 368 : x < 10200 ? (x - 9000) * 20 : x < 16000 ? 24000 - (x - 10200) * 4 : 800; return v < 368 ? 368 : v;
    case BREATHE: v = x < 13000 ? x * 5 / 2 : x < 16000 ? 32500 - (x - 13000) * 9 : x < 26000 ? 5500 + (sinq((uint32_t)(x - 16000) * 214748u) * 5 >> 3) : 5500 - (x - 26000) * 3 / 4; return v < 400 ? 400 : v;
    case FLUTTER: return 22000 + (sinq(p) * 10 >> 5);
    case SAWING: return x < 1600 ? x * 20 : x < 17000 ? 32000 - (x - 1600) / 3 : x < 20000 ? 26800 - (x - 17000) * 8 : 2800;
    case WANDER: return 5000 + rm.wander * 27 / 32;
    default: return 26000;
  }
}
static void room_block(void) {
  const room_t *R;
  int32_t i, want, un, g, fa, fb, qb, ca, cb, a1, b1, da, db, hg, dread, top = 0;
  uint32_t inc[6];
  for (i = 0; i < N; i++) room_l[i] = room_r[i] = 0;
  /* which room, and how loud. Another picture: this one goes out, then the next comes in */
  want = rm_pick < ROOMS ? rm_pick : 0;
  if (rm.cur != want || rm_mute) {
    rm.fade -= rm_mute ? 220 : 45;
    if (rm.fade <= 0) { rm.fade = 0; if (rm.cur != want) { rm.cur = want; rm.omen = 0; rm.quiet = 0; rm.next = 90000; for (i = 0; i < 3; i++) es[i].on = 0; for (i = 0; i < 8; i++) rm.s[i] = 0; } }
  } else if (rm.fade < 32768) { rm.fade += 26; if (rm.fade > 32768) rm.fade = 32768; }
  R = &ROOM[rm.cur];
  rm.quiet = hands ? 0 : rm.quiet < 90000000 ? rm.quiet + N : rm.quiet;
  un = G.unrest;
  /* the silence: when you let go the room grows, and something in it answers */
  i = clampi((rm.quiet / 441 - 120) * 32768 / 900, 0, 32768);
  rm.swell += (i - rm.swell) / (i > rm.swell ? 500 : 700);
  dread = rm.swell * G.silence / 100;
  i = rm.cur == 3 ? pic_q : -1;                                          /* he breathes when he comes, also while you play */
  if (i >= 0 ? i < 1000 : !rm.quiet) rm.omen = 0;
  else if (!rm.omen && G.silence && (i >= 0 ? i > R->at * 100 : rm.quiet > R->at * 4410)) { rm.omen = 1; ev_start(R->om, SND[R->om].rep); }
  i = LEVEL_NOW * LEVEL_NOW * 3;                                             /* 0..30000 */
  rm.gain += (i - rm.gain) / 40;
  if (rm.gain < 6 && !LEVEL_NOW) { rm.gain = 0; rm_vu = 0; return; }
  g = mulq(rm.gain, rm.fade, 15) * R->trim >> 6;
  g += mulq(g, dread * 3 / 2, 15);
  rm.tone += ((G.tone - 50) * 184 - rm.tone) / 60;                       /* 36 semitones either way */
  i = 0;
  if (G.tune && rm_root >= 0) { i = (rm_root - R->hn % 12 + 18) % 12 - 6; i *= 256; }
  if (!rndi(3)) rm.tune += clampi(i - rm.tune, -1, 1);                   /* it slides, a semitone a second */
  rm.la += 62330682u / (R->ap ? R->ap : 50u);
  rm.lb += 62330682u / (R->bp ? R->bp : 50u);
  if (rndi(700) == 0) rm.wto = rndi(32768);
  rm.wander += (rm.wto - rm.wander) / 420;
  /* small sounds */
  rm.next -= N;
  if (rm.next <= 0) {
    rm.next = un ? clampi(R->gap * 441 * (50 + rndi(100)) / (un + 4) * 54, 9000, 9000000) : 200000;
    if (un && rm.fade > 20000) { int y = rndi(5) < 3 ? R->e1 : R->e2; i = SND[y].rep; ev_start(y, i > 2 ? 2 + rndi(i) : i); }
  }
  /* the two noises */
  i = sinq(rm.la) + (sinq(rm.la / 3u + (rm.la >> 5)) >> 1);
  fa = fc8(R->an * 256 + rm.tone + mulq(i, R->ad * 256 * (20 + un) / 70, 16));
  fb = fc8(R->bn * 256 + rm.tone / 2 + (R->bs == WANDER ? (rm.wander - 16384) * 9 / 64 * (20 + un) / 70 : 0));
  qb = 65536 / R->bq;
  ca = (int32_t)(root_u((uint32_t)(33554432 / fa)) << 5); cb = mulq((int32_t)(root_u((uint32_t)(33554432 / fb)) << 5), (int32_t)root_u((uint32_t)qb << 15), 15);
  a1 = mulq(g, R->al * 328, 15) * (24 + (sinq(rm.la + 900000000u) >> 12)) / 32;
  b1 = mulq(mulq(g, R->bl * 328, 15), move_of(R->bs, rm.lb), 15);
  da = a1 - rm.a0; db = b1 - rm.b0;
  /* the hum. A neon tube is never quite sure */
  if (R->ht == H_BUZZ || R->ht == H_WHINE) { if (rndi(9000) < un / 4) rm.flick = 6 + rndi(26); if (rm.flick) rm.flick--; }
  else rm.flick = 0;
  hg = mulq(g, R->hl * 328, 15);
  if (rm.flick && rm.flick % 7 < 4) hg /= 5;
  for (i = 0; i < 4; i++) inc[i] = (uint32_t)(((uint64_t)inc8(R->hn * 256 + rm.tune) * HR[R->ht][i]) >> 10);
  inc[4] = (uint32_t)(((uint64_t)inc[0] * 1085u) >> 10); inc[5] = inc[4] * 2u + 40000u;  /* what comes in the silence: the note beside it, a semitone up */
  for (i = 0; i < N; i++) {
    uint32_t z = rnd();
    int32_t n1 = ((int32_t)(z >> 16) - 32768) * 16, n2 = ((int32_t)(z & 65535u) - 32768) * 16, h, l, r, x, y, *s = rm.s;
    int32_t ga = rm.a0 + da * i / N, gb = rm.b0 + db * i / N;
    s[0] += mulq(fa, s[1], 15); h = n1 - s[0] - mulq(45000, s[1], 15); s[1] += mulq(fa, h, 15);
    s[2] += mulq(fa, s[3], 15); h = n2 - s[2] - mulq(45000, s[3], 15); s[3] += mulq(fa, h, 15);
    s[4] += mulq(fb, s[5], 15); h = n1 - s[4] - mulq(qb, s[5], 15); s[5] += mulq(fb, h, 15);
    s[6] += mulq(fb, s[7], 15); h = n2 - s[6] - mulq(qb, s[7], 15); s[7] += mulq(fb, h, 15);
    l = mulq(mulq(s[0] >> 4, ca, 10), ga, 15) + mulq(mulq(s[5] >> 4, cb, 10), gb, 15);
    r = mulq(mulq(s[2] >> 4, ca, 10), ga, 15) + mulq(mulq(s[7] >> 4, cb, 10), gb, 15);
    x = (sinq(rm.ph[0]) * HL[R->ht][0] + sinq(rm.ph[1]) * HL[R->ht][1]) / 200;
    y = sinq(rm.ph[2]) * HL[R->ht][2] / 100; h = sinq(rm.ph[3]) * HL[R->ht][3] / 100;
    if (dread) x += mulq((sinq(rm.ph[4]) >> 1) + (sinq(rm.ph[5]) >> 2), dread, 15);
    for (z = 0; z < 6; z++) rm.ph[z] += inc[z];
    l += mulq(x + (y * 3 + h) / 4, hg, 15);
    r += mulq(x + (y + h * 3) / 4, hg, 15);
    room_l[i] = l; room_r[i] = r;
    sendb[i] += (l + r) * 5 / 4;                    /* a third of it into the reverb */
  }
  rm.a0 = a1; rm.b0 = b1;
  for (i = 0; i < 3; i++) if (es[i].on) ev_block(&es[i], g);
  for (i = 0; i < N; i += 4) { int32_t x = room_l[i] < 0 ? -room_l[i] : room_l[i]; if (x > top) top = x; }
  if (top > rm_vu) rm_vu = top;
}

/* how loud a lit note is, Q12, for each sound: measured, so that a chord lies at the same level in all of them and has somewhere to grow */
static const uint16_t LIT_T[21] = {1509, 2500, 3689, 2004, 4211, 872, 2527, 1718, 1158, 431, 970, 1060, 616, 468, 401, 632, 915, 1784, 1077, 454, 350};
static const uint8_t ANS_T[21] = {79, 84, 99, 52, 88, 40, 68, 47, 29, 31, 26, 30, 20, 21, 33, 33, 32, 49, 52, 14, 24};   /* and its answers, 32 as they come */
static volatile int32_t lit_g = 1509, ans_g = 32;
static int32_t lit_m;        /* the same, less when many lie there */
/* ---- orders from loop() */
enum { Q_ON, Q_OFF, Q_DRIFT, Q_PANIC, Q_HUSH, Q_LIT, Q_OUT, Q_DARK, Q_ANSWER, Q_WAKE };
static volatile uint32_t oq[32];
static volatile uint32_t oq_w, oq_r;
static uint8_t cur_patch[156], lit_patch[156];  /* lit_patch: the same sound, but it comes slowly and never dies (lit_out, main.c) */
static uint8_t ans_own;                         /* the sound is quick: it answers in its own voice. Else a soft bell does */
static volatile uint8_t sw_note[128];           /* how far each lit note is to swell, 0..100 */
static int order(int what, uint32_t a, uint32_t b) {
  if (oq_w - oq_r >= 32u) return 0;
  oq[oq_w & 31u] = (uint32_t)what << 28 | a << 8 | b; oq_w++;
  return 1;
}
static void lead_off(int key) { int i; for (i = 0; i < MAXV; i++) if (vo[i].on && !vo[i].band && !vo[i].lit && vo[i].key == key) v_off(&vo[i]); }
static void lit_off(int key) { int i; for (i = 0; i < MAXV; i++) if (vo[i].on && vo[i].lit && (key < 0 || vo[i].key == key)) v_off(&vo[i]); }
static void obey(void) {
  while (oq_r != oq_w) {
    uint32_t q = oq[oq_r & 31u], a = q >> 8 & 0xFFFFFu, b = q & 255u;
    int i, n = 0;
    voice_t *v;
    oq_r++;
    switch (q >> 28) {
      case Q_ON: lead_off((int)a); v_start(cur_patch, (int)a, (int)b); ev_hit = 255; ev_key = (uint8_t)a; melody_step++; break;
      case Q_OFF: lead_off((int)a); break;
      case Q_DRIFT:                                 /* a note comes back. It never takes a voice from your hands */
        for (i = 0; i < MAXV; i++) n += vo[i].on && !vo[i].band && vo[i].down;
        if (n > vmax - 3) break;
        v = v_start(cur_patch, (int)(a & 127u), 40 + (int)(b >> 2));
        v->band = 1; v->left = (int32_t)(a >> 7) * 4410 / N; v->g = (int32_t)b * 12;
        if (ev_hit < 60) ev_hit = 60;
        break;
      case Q_PANIC: for (i = 0; i < MAXV; i++) if (vo[i].on && !vo[i].band && !vo[i].lit) v_off(&vo[i]); break;
      case Q_HUSH: for (i = 0; i < MAXV; i++) if (vo[i].on && vo[i].band) v_off(&vo[i]); break;
      case Q_LIT: lit_off((int)a); v = v_start(lit_patch, (int)a, (int)b); v->lit = 1; v->mc = lit_m; if (ev_hit < 150) ev_hit = 150; break;
      case Q_OUT: lit_off((int)a); break;
      case Q_DARK: lit_off(-1); break;
      case Q_ANSWER:                                /* a note of its own. Like the drift, never at the cost of the hands */
        for (i = 0; i < MAXV; i++) n += vo[i].on && vo[i].down;
        if (n > vmax - 2) break;
        v = v_start(ans_own ? cur_patch : AMB[2], (int)(a & 127u), 60 + (int)(b >> 3));
        v->band = 1; v->left = (int32_t)(a >> 7) * 4410 / N; v->g = (int32_t)b * (ans_own ? 13 : 21) * ans_g / 32;
        if (ev_hit < 90) ev_hit = 90;
        break;
      case Q_WAKE: {                                /* the room heard you: one of its sounds */
        const room_t *R = &ROOM[rm.cur];
        int y = rndi(2) ? R->e1 : R->e2;
        ev_start(y, SND[y].rep);
        if (rm.next < 5 * 44100) rm.next = 5 * 44100;
        break;
      }
      default: break;
    }
  }
}
/* a lit note swells slowly, and sinks back a little slower */
static void swelling(void) {
  static const uint16_t MANY[13] = {4096, 5600, 5000, 4500, 4096, 3750, 3450, 3200, 3000, 2850, 2700, 2600, 2500};
  int i, n = 0;
  int32_t top = 0;
  for (i = 0; i < MAXV; i++) n += vo[i].on && vo[i].lit && vo[i].down;
  n = mulq(lit_g, MANY[n > 12 ? 12 : n], 12);
  if (!lit_m) lit_m = n;
  lit_m += n > lit_m ? (n - lit_m + 255) >> 8 : (n - lit_m) / 256;
  for (i = 0; i < MAXV; i++) {
    voice_t *v = &vo[i];
    int32_t w;
    if (!v->on || !v->lit) continue;
    w = v->down ? sw_note[v->key & 127] * 327 : 0;
    v->sw += (w - v->sw) / (w > v->sw ? 700 : 1100);
    if (!w && v->sw < 1100) v->sw -= v->sw > 0;
    v->mc = lit_m + mulq(lit_m * 3 / 2, v->sw, 15);     /* 8 dB */
    v->mm = 4096 + mulq(3700, v->sw, 15);
    if (v->sw > top) top = v->sw;
  }
  fx_open += (top - fx_open) / 64;
  if (!top && fx_open < 64) fx_open = 0;
}

static void intro_block(void);                  /* intro.h */
void audio(int32_t *out, uint32_t frames) {
  uint32_t t0 = micros(), us, at;
  static int32_t calm;
  for (at = 0; at + N <= frames; at += N) {
    int i, j;
    int32_t pk = 0;
    for (i = 0; i < N; i++) lead[i] = band[i] = sendb[i] = cutoff[i] = 0;
    obey();
    swelling();
    for (i = 0; i < MAXV; i++) if (vo[i].on && !vo[i].band) vo[i].on = (uint8_t)v_render(&vo[i], lead);
    for (i = 0; i < N; i += 4) { int32_t x = lead[i] < 0 ? -lead[i] : lead[i]; if (x > pk) pk = x; }
    pk = (pk >> 8) * fx_vol * 2 / 3;                /* what you play yourself: not the room, not what drifts */
    if (pk > au_peak) au_peak = pk;
    for (i = 0; i < MAXV; i++) {
      voice_t *v = &vo[i];
      if (!v->on || !v->band) continue;
      for (j = 0; j < N; j++) vbuf[j] = 0;
      if (v->left >= 0 && !v->left--) v_off(v);
      v->on = (uint8_t)v_render(v, vbuf);
      for (j = 0; j < N; j++) lead[j] += mulq(vbuf[j], v->g, 12);
    }
    for (i = 0; i < N; i++) lead[i] += cutoff[i];
    for (i = j = 0; i < MAXV; i++) j += vo[i].on && vo[i].down;
    many = j > 1;
    room_block();
    intro_block();
    fx_block(out + 2 * at);
  }
  /* a safety catch: if a block takes too long, play fewer notes at once instead of crackling */
  us = micros() - t0;
  au_load += ((int32_t)us - au_load) / 8;
  if (us > 4500u) { if (vmax > 6) vmax--; calm = 0; }
  else if (us < 3300u && ++calm > 170) { if (vmax < 12) vmax++; calm = 0; }
}
