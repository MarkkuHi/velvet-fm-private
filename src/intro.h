/* SPDX-License-Identifier: GPL-3.0-only */
/* VELVET FM: what comes when it is switched on. Black, then a lamp finds a red velvet curtain, the name, and the curtain parts on the first view.
 * A soft chord grows meanwhile. All worked out live, our own. Any key, button, knob or MIDI note ends it at once, and counts as usual. */
enum { IN_LAMP = 300, IN_NAME = 1500, IN_OPEN = 4300, IN_END = 7300 };
static struct { uint32_t t0; int32_t t; uint8_t on, open; int32_t half, name; uint8_t fold[256], lx[240]; } in;
static volatile uint8_t in_snd;                 /* 0 silent, 1 the chord, 2 on its way out, quickly */

/* ---- the chord, D minor nine, note by note. In audio(), after the room; it takes no voice */
static void intro_block(void) {
  static const uint8_t NOTE[7] = {38, 45, 50, 53, 57, 60, 64}, AMP[7] = {40, 26, 24, 20, 18, 14, 13};
  static const uint16_t AT[7] = {200, 700, 1300, 2000, 2700, 3400, 4300};
  static uint32_t pa[7], pb[7], n;
  static int32_t was[7], cut = 32768;
  int32_t ms = (int32_t)(n * 10u / 441u), i, j;
  if (!in_snd) return;
  if (in_snd == 2) cut -= cut > 230 ? 230 : cut;
  for (j = 0; j < 7; j++) {
    int32_t q = clampi((ms - AT[j]) * 20, 0, 32768), r = clampi(32768 - (ms - 5600) * 11, 0, 32768), g, d;   /* 1.6 s up, 3 s down */
    uint32_t a = inc8(NOTE[j] * 256 - 3), b = inc8(NOTE[j] * 256 + 3);
    q = mulq(mulq(q, q, 15), 98304 - 2 * q, 15);
    g = mulq(mulq(mulq(q, mulq(r, r, 15), 15), cut, 15), AMP[j] * 75, 15);
    d = g - was[j];
    for (i = 0; i < N; i++) {
      int32_t e = was[j] + d * i / N, x = mulq(sinq(pa[j]) + (sinq(pa[j] * 2u) >> 3), e, 15), y = mulq(sinq(pb[j]) + (sinq(pb[j] * 2u) >> 3), e, 15);
      room_l[i] += x + y / 3; room_r[i] += y + x / 3;
      sendb[i] += (x + y) * 2;
      pa[j] += a; pb[j] += b;
    }
    was[j] = g;
  }
  n += N;
  if (ms > 8700 || !cut) in_snd = 0;
}

/* ---- the curtain */
static void intro_start(uint32_t t) { in.t0 = t; in.t = 0; in.on = 1; in.open = 0; in_snd = 1; }
static void intro_clock(uint32_t t) {           /* once a picture */
  int i;
  int32_t q;
  in.t = (int32_t)(t - in.t0);
  q = eramp(in.t, IN_OPEN, IN_END - IN_OPEN);
  in.half = 120 - (q * 121 >> 16);              /* how wide each half still is */
  in.name = clampi((in.t - IN_NAME) * 32 / 1000, 0, 32) - clampi((in.t - IN_OPEN) * 32 / 500, 0, 32);
  for (i = 0; i < 256; i++) {                   /* the folds: no two alike, and the light slides over them */
    uint32_t p = (uint32_t)i * 219043332u;
    int32_t a = sinq(p + (uint32_t)(sinq((uint32_t)i * 50331648u) * 24000) + (uint32_t)in.t * 60000u), b = sinq((uint32_t)i * 92274688u + 700000000u - (uint32_t)in.t * 41000u);
    a = 32768 + a; a = mulq(a, a, 16);          /* 0..65535, a narrow crest and a wide shadow */
    in.fold[i] = (uint8_t)clampi((a * 3 / 4 >> 8) + (b >> 10) + 34, 6, 255);
  }
  q = ramp(in.t, IN_LAMP, 2000) >> 8;           /* the lamp */
  for (i = 0; i < 240; i++) { int32_t d = i - 120; in.lx[i] = (uint8_t)clampi(q * (15000 - d * d) / 15000 - 1, 0, 255); }
}
static void intro_over(void) {                  /* onto the strip, over whatever is there */
  int x, y;
  for (y = 0; y < STRIP; y++) {
    int Y = y + sy, d = Y - 112, sway = sinq((uint32_t)Y * 9000000u + (uint32_t)in.t * 250000u) >> 13;
    int32_t ly = clampi(256 - d * d / 72, 36, 256);
    uint16_t *o = sb + y * 240;
    for (x = 0; x < 240; x++) {
      int e = x < 120 ? x : 239 - x, u, l;      /* from the side of the stage */
      if (e >= in.half) continue;
      u = e * 120 / in.half;                    /* pulled aside, the cloth is the same: the folds stand closer */
      if (x >= 120) u = 247 - u;
      l = in.fold[(u + sway) & 255] * in.lx[x] >> 8;
      l = l * ly >> 8;
      if (in.open && in.half - e < 9) l = l * (in.half - e + 3) / 12;
      l = l * 2 + BAYER[(Y & 3) * 4 + (x & 3)];
      o[x] = rgb(l * 7 / 16, l > 230 ? (l - 230) / 5 : 0, l / 20 + (l > 330 ? (l - 330) / 8 : 0));
    }
  }
  if (in.name > 0) {
    int k = in.name;
    if (k > 16) say_at("VELVET FM", 121, 90, rgb(20, 0, 4), LARGE, 1);
    say_at("VELVET FM", 120, 88, rgb(130 + 118 * k / 32, 10 + 224 * k / 32, 16 + 192 * k / 32), LARGE, 1);
    say_at(synth ? "SYNTH" : "AMBIENT", 120, 134, rgb(130 + 125 * k / 32, 10 + 166 * k / 32, 16 + 48 * k / 32), SMALL, 1);
  }
}
