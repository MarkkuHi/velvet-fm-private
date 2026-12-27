/* Where: the views of the night (night.h), eight places, and one man out walking. Time in ms, the rest Q16.
 * While you play the evening goes on. When you stop, he finishes his step, and turns to you. The cars stop too.
 * The camera never moves: it stands, and then it stands somewhere else. */
#define F1 65536
static int32_t fmul(int32_t a, int32_t b) { return mulq(a, b, 16); }
static int32_t cl01(int32_t v) { return v < 0 ? 0 : v > F1 ? F1 : v; }
static int32_t ease(int32_t q) { q = cl01(q); return fmul(fmul(q, q), 3 * F1 - 2 * q); }
static int32_t ramp(int32_t t, int32_t from, int32_t len) { t -= from; return t <= 0 ? 0 : t >= len ? F1 : (t << 8) / len << 8; }  /* 0..1 */
static int32_t eramp(int32_t t, int32_t from, int32_t len) { return ease(ramp(t, from, len)); }
static int32_t mixq(int32_t a, int32_t b, int32_t q) { return a + mulq(b - a, q, 16); }
static int32_t wob(uint32_t t, int32_t rate) { return sinq(t * (uint32_t)rate); }  /* a slow sine, Q15. rate: 684 is one radian a second */

static struct { int32_t lv, hit, kick, on; } se;       /* what the pictures hear */
typedef struct { int32_t turn, v, smile, quiet, blink, next, act, av; } mind_t;
static mind_t mi;
static struct { int16_t who, place, walker; uint8_t plan, flip; uint8_t half, out; uint32_t t0; int32_t t, dur, half_at, out_at; } sh = {0, 0, -1, 0, 0, 0, 0, 0, 0, 30000, 0, 0};
static uint32_t shots, stay;
static int32_t ex1;                                    /* the water */
static struct { int32_t x, v, ph, turn, tv, rest, quiet, act, in; } wk;
static int walker_named;

#define W_(x) Q((x) * 2 / 3.0)                               /* a place in a 240 picture */
static int32_t dusk = 256;                     /* places: how far the view has faded in, Q8 */
static void halo(int32_t x, int32_t y, int32_t r, uint32_t c, int32_t a) { a = (a * dusk >> 8) & ~7; if (a > 0) op(O_HALO, x, y, r, clampi(a, 0, 380), c); }
static void steam(int32_t x, int32_t y, int h, int w, int32_t a) {  /* three threads that climb, sway and thin out */
  int i, j;
  for (i = 0; i < 3; i++)
    for (j = (int)((uint32_t)sh.t / 45u % 4u); j < h; j += 4) {
      int32_t s = sinq((uint32_t)(j * 38000000) - (uint32_t)(sh.t / 33) * 9000000u + (uint32_t)i * 1300000000u);
      int32_t k = a * (h - j) / h * (j < 8 ? j + 2 : 10) / 10;
      op(O_LIT, x + (s * (w * (h + 5 * j)) / (h * 5) >> 15) + (i - 1) * w / 2, y - j, j > h / 2 ? 3 : 2, k >> 2, 0xD6C8B4);
    }
}
static int32_t lamp_ = 256;
static void moths(int32_t x, int32_t y, int32_t u, int n) {
  int i;
  for (i = 0; i < n; i++) {
    int32_t r = 7 + i * 4, a = wob((uint32_t)u + (uint32_t)i * 3000u, 1500000 + i * 220000), b = wob((uint32_t)u + (uint32_t)i * 5000u, 2100000 + i * 160000);
    op(O_DOT, x + (a * r >> 15) + (b * r >> 17), y + 4 + (b * r * 6 / 10 >> 15), (u / 60 + i) & 1 ? 2 : 1, 32, dim(0xECD6AA, lamp_));
  }
}
#include "night.h"

/* ---- the places. Two views of each, or one while somebody walks through it */
static const uint8_t PUDDLE[8] = {130, 0, 134, 0, 138, 0, 140, 0}, GROUND[8] = {155, 156, 156, 152, 156, 157, 157, 157};
static const uint8_t CAMS[8][2] = {{28, 95}, {30, 74}, {0, 92}, {8, 60}, {0, 94}, {64, 22}, {92, 4}, {24, 95}};
static const uint8_t ROAD[8][4] = {{0}, {121, 117, 156, 164}, {0}, {0}, {0}, {121, 107, 122, 164}, {0}, {0}};
static const uint8_t CAR_Y[8] = {148, 0, 148, 0, 152, 0, 153, 146};
/* where he can stand, if you are silent long enough: x, feet, height. Two for each place, one for each view */
static const uint8_t STAND[8][2][3] = {{{120, 124, 17}, {196, 124, 19}}, {{112, 124, 11}, {112, 124, 11}}, {{117, 45, 10}, {188, 52, 10}}, {{60, 103, 11}, {150, 103, 11}},
  {{77, 124, 13}, {214, 123, 14}}, {{148, 27, 7}, {54, 111, 6}}, {{188, 138, 9}, {33, 88, 10}}, {{108, 131, 16}, {150, 128, 16}}};
static int32_t night, fig_t;
static struct { uint8_t on; int32_t x, p, v, held; } lt;  /* the lamp that is carried over the bridge, or the car on the road. p 0 far, 1 here */
static void bake_lamps(const place_t *P) {
  int i, x, y;
  for (i = 0; i < 128 * 80; i++) lightmap[i] = 0;
  lampn = P->lamps > 15 ? 15 : P->lamps;
  for (i = 0; i < lampn; i++) {
    const lamp_t *l = &LAMPS[P->lamp + i];
    int32_t r = l->r, k = 65536 / (r * r);
    for (y = clampi((l->y - r) / 2, 0, 79); y < clampi((l->y + r) / 2, 0, 80); y++)
      for (x = clampi((l->x - r) / 2, 0, 127); x < clampi((l->x + r) / 2, 0, 128); x++) {
        int32_t dx = 2 * x - l->x, dy = (2 * y - l->y) * 9 / 8, q = 256 - ((dx * dx + dy * dy) * k >> 8), o;
        if (q <= 0) continue;
        q = (q * q >> 8) * l->s >> 10;  /* 0..15 */
        o = lightmap[y * 128 + x];
        if (q > (o & 15)) lightmap[y * 128 + x] = (uint8_t)(i << 4 | (q > 15 ? 15 : q));
      }
  }
}
static void survey(void) {  /* what shows in each strip from here: windows, signs, water, lamps */
  int i, x, y, c0 = (int)(vw.cam >> 16);
  for (i = 0; i < 10; i++) use_n[i] = use_l[i] = 0, use_w[i] = use_a[i] = 0;
  for (y = 0; y < 240; y++) {
    int32_t vy = y * 2 / 3, m = mirror(vy, y);
    const uint8_t *s, *l;
    i = y / STRIP;
    if (m >= 0) vy = m;
    s = big + vy * 256; l = lightmap + (vy >> 1) * 128;
    for (x = c0; x < c0 + 161 && x < 256; x++) {
      int c = s[x], g = c >> 4;
      if (g == 5) use_w[i] |= (uint8_t)(1u << (c & 7)); else if (g == 6) use_n[i] |= (uint16_t)(1u << (c & 15)); else if (g == 7) use_a[i] = 1;
      if (l[x >> 1] & 15) use_l[i] |= (uint16_t)(1u << (l[x >> 1] >> 4));
    }
  }
}
static void setc(int i, int32_t r, int32_t g, int32_t b) { lut3[i][0] = (uint8_t)clampi(r, 0, 255); lut3[i][1] = (uint8_t)clampi(g, 0, 255); lut3[i][2] = (uint8_t)clampi(b, 0, 255); }
static uint32_t sum3(int i) { return (uint32_t)lut3[i][0] << 16 | (uint32_t)lut3[i][1] << 8 | lut3[i][2]; }
#define PY(y) ((y) * 3 / 2)
#define PW(x) PX((x) * F1)                 /* a whole column of the map */

/* somebody in the dark, a small case in his hand. x y: where he stands, h: how tall, all in the map */
static void figure(int x, int y, int h, uint32_t c) {
  int X = PW(x), Y = PY(y), H = PY(h), w = H / 4 + 1;
  op(O_LINE, X - H / 14, Y - H, H / 7 + 1, H / 6 + 1, c);
  op(O_LINE, X - w / 2, Y - H + H / 6 + 1, w + 1, H * 4 / 10, c);
  op(O_LINE, X - w / 2 + 1, Y - H * 45 / 100, w - 1, H * 45 / 100, c);
  if (H > 14) { op(O_LINE, X + w / 2 + 1, Y - H / 3, H / 7 + 1, H / 8 + 1, c); op(O_LINE, X - H / 14 - 1, Y - H, H / 7 + 3, 1, c); }
}
static mover_t *send_(int kind, int d, int32_t speed) {  /* in from outside the picture */
  int i;
  for (i = 0; i < 3; i++) if (!mo[i].on) {
    mover_t *m = &mo[i];
    m->on = 1; m->kind = (uint8_t)kind; m->d = (int8_t)d; m->paint = (uint8_t)(hash(shots * 3u + (uint32_t)i + (uint32_t)sh.half) % 7u);
    m->empty = hash(shots + 31u + (uint32_t)i) < 20000u; m->dark = 0;
    m->x = vw.cam + (d > 0 ? -30 : 190) * F1; m->v = speed; m->dist = 0;
    m->y = kind == M_CAT ? GROUND[sh.place] - 9 : kind == M_WEED ? 150 : CAR_Y[sh.place] + (d > 0 ? 3 : -1);
    return m;
  }
  return 0;
}
/* what crosses the picture keeps going while you play. When you stop, it brakes and waits. It is never taken away in the middle */
static int movers(int32_t dt) {
  int i, n = 0, j;
  for (i = 0; i < 3; i++) {
    mover_t *m = &mo[i];
    int32_t top = m->kind == M_CAT ? Q(30) : m->kind == M_WEED ? Q(26) : Q(37), h = dt * 66, X, Y;
    if (!m->on) continue;
    n++;
    X = (m->x - vw.cam) >> 16;
    if (mi.quiet > 260 && X > 24 && X < 136) { m->v -= fmul(m->kind < M_CAT ? Q(46) : Q(120), h); if (m->v < 0) m->v = 0; }
    else if (!mi.quiet || m->v || X <= 24 || X >= 136) { m->v += fmul(Q(24), h); if (m->v > top) m->v = top; }
    m->x += m->d * fmul(m->v, h);
    m->dist += fmul(m->v, h);
    if (m->kind < M_CAT) m->dark = !m->v && mi.quiet > 4200;  /* it has waited a while: the lamps go out */
    if (m->d > 0 ? X > 194 : X < -34) { m->on = 0; continue; }
    if (m->kind > M_WAGON) continue;
    X = PX(m->x); Y = PY(m->y);
    op(O_SHADOW, X, Y, 24, 190, 0);
    if (!m->dark && night > 40) {
      static const uint8_t BX[5] = {22, 30, 40, 53, 68}, BR[5] = {7, 9, 12, 16, 20}, BA[5] = {150, 110, 80, 52, 30};
      for (j = 0; j < 5; j++) halo(X + m->d * BX[j], Y - 5 + j, BR[j], 0xFFECBE, BA[j] * night >> 7);
      halo(X - m->d * 20, Y - 6, m->v ? 9 : 15, 0xFF2814, (m->v ? 130 : 260) * night >> 8);
      if (vw.wet) for (j = 0; j < 4; j++) { op(O_LIT, X + m->d * (19 + (j & 1)), Y + 5 + j * 4, 3, 110 - j * 22, 0xFFF0C8); op(O_LIT, X - m->d * (19 + (j & 1)), Y + 5 + j * 4, 3, 120 - j * 24, 0xFF2010); }
    }
  }
  return n;
}
/* the road over the hill. Lamps come nearer, or two red ones go away. If you stop, they stop */
static int road(int32_t dt) {
  const uint8_t *R = ROAD[sh.place];
  int32_t h = dt * 66, p, w, x, y, r, a, i;
  if (!lt.on) return 0;
  lt.held = mi.quiet > 300 ? lt.held + dt : 0;
  lt.v += (((lt.held && lt.p > Q(.12) && lt.p < Q(.9)) ? 0 : Q(.115)) - lt.v) * clampi(dt, 0, 100) / 420;
  lt.p += (lt.on == 1 ? 1 : -1) * fmul(lt.v, h);
  if (lt.p > Q(1.4) || lt.p < 0) { lt.on = 0; return 0; }
  p = fmul(fmul(lt.p, lt.p), lt.p);
  y = PY(R[1]) + mulq(PY(R[3] - R[1]), p, 16);
  w = 2 + (p * 21 >> 16);
  x = PX(mixq(R[0] * F1, R[2] * F1, p)) - (lt.on == 1 ? w * 2 : -w);
  r = 3 + (p * 23 >> 16);
  a = lt.p < Q(.1) ? lt.p / 26 : 250;
    if (w > 5) {  /* close enough to see what it is */
    op(O_LINE, x - w * 3 / 4, y - w * 5 / 4, w * 3 / 2, w * 3 / 4, 0x0E0E14);
    op(O_LINE, x - w - 2, y - w / 2, 2 * w + 5, w, dim(0x3A2A34, mday));
    op(O_LINE, x - w, y + w / 2, w / 2, w / 3 + 1, 0x060608); op(O_LINE, x + w / 2 + 1, y + w / 2, w / 2, w / 3 + 1, 0x060608);
  }
  if (lt.held > 4600) return 1;  /* out. Only the engine, if you listen */
  if (lt.on == 1) {
    for (i = -1; i < 2; i += 2) { halo(x + i * w, y, r, 0xFFF0C8, a); op(O_DOT, x + i * w - (p * 2 >> 16), y - 1, 2 + (p * 5 >> 16), 32, 0xFFFFF0); }
    halo(x, y + r, r * 2, 0xFFE6B0, a / 4);
  } else for (i = -1; i < 2; i += 2) { halo(x + i * w, y, r * 2 / 3 + (lt.held ? 3 : 0), 0xFF2010, lt.held ? 300 : a * 2 / 3); op(O_DOT, x + i * w, y, 1 + (p * 4 >> 16), 32, lt.held ? 0xFF7850 : 0xE02818); }
  return 1;
}
/* somebody carries a lamp over the bridge. When you stop he stands still, and after a while he puts it out */
static int lantern(int32_t dt) {
  int32_t X, Y = PY(99), sw, i;
  if (!lt.on) return 0;
  lt.held = mi.quiet > 300 ? lt.held + dt : 0;
  if (!lt.held) lt.x += fmul(Q(9.5), dt * 66);
  if (lt.x > vw.cam + 172 * F1) { lt.on = 0; return 0; }
  X = PX(lt.x);
  sw = lt.held ? 0 : wob((uint32_t)sh.t, 3300000) * 2 >> 15;
  figure(lt.x >> 16, 103, 12, 0x0A090E);
  if (lt.held > 3800) return 1;
  halo(X + 6 + sw, Y, 24 + (se.hit * 6 >> 16), 0xFFC878, 270);
  op(O_DOT, X + 5 + sw, Y - 1, 3, 32, 0xFFF4D0);
  for (i = 0; i < 5; i++) op(O_LIT, X + 5 + (wob((uint32_t)sh.t + (uint32_t)i * 400u, 2600000) * (1 + i) >> 15), PY(126) + i * 6, 4, 120 - i * 20, 0xFFC878);
  return 1;
}
static void walk(int32_t u, int32_t dt, const int32_t *M, int32_t fade) {
  static const uint8_t PACE[6] = {20, 16, 20, 16, 17, 18};
  static const uint16_t STRIDE[6] = {326, 220, 312, 249, 256, 277};
  const uint8_t *pal;
  int d = sh.flip ? -1 : 1, pause, go, n = sh.walker, i, j;
  int32_t A0 = vw.cam + (d > 0 ? -30 * F1 : 190 * F1), h = dt * 66 / 4, stop = vw.cam + 74 * F1, lg[3] = {0, 0, 0}, c;
  if (!wk.in) { wk.in = 1; wk.x = A0; wk.v = wk.turn = wk.tv = wk.rest = wk.quiet = 0; wk.ph = Q(.3); wk.act = F1; }
  wk.quiet = se.on ? 0 : wk.quiet + dt;
  pause = (d > 0 ? wk.x > stop : wk.x < stop) && wk.rest < 5500;
  go = u > 1500 && !pause && wk.quiet < 350 && wk.turn < Q(.04);
  if (pause && !wk.v && se.on) wk.rest += dt;
  for (i = 0; i < 4; i++) {
    int32_t left = (Q(.8) - (wk.ph & 32767)) & 32767, still = left < 2000 || left > 30768, w;
    if (go) { wk.v += h * 20; if (wk.v > PACE[n] * F1) wk.v = PACE[n] * F1; }
    else if (wk.v > 0) { if (still && wk.v < 9 * F1) wk.v = 0; else { wk.v -= h * 17; if (wk.v < Q(6.5)) wk.v = Q(6.5); } }
    wk.x += d * fmul(wk.v, h);
    wk.ph = (wk.ph + fmul(wk.v, h) * 10 / STRIDE[n]) & 65535;
    w = !wk.v && wk.quiet > 600 ? F1 : 0;
    wk.tv = clampi(wk.tv + fmul((w - wk.turn) * 4 - wk.tv * 4, h), -Q(.5), Q(.42));
    wk.turn = cl01(wk.turn + fmul(wk.tv, h));
  }
  if (d > 0 ? wk.x > vw.cam + 186 * F1 : wk.x < vw.cam - 26 * F1) wk.in = 2;  /* gone */
  show(&p1, S_WALK0 + n, wk.v > 0 ? 6 + ((wk.ph * 16 + 32768) >> 16 & 15) : (wk.turn * 5 + 32768) >> 16);
  vw.walker = n; vw.wx = wk.x; vw.wy = GROUND[sh.place]; vw.wflip = d < 0;
  c = lightmap[(vw.wy - 24) / 2 * 128 + clampi(wk.x >> 17, 0, 127)];
  if (c & 15) for (j = 0; j < 3; j++) lg[j] = clampi((lampc[c >> 4][j] * (c & 15) >> 5) & ~15, 0, 140);
  pal = PALETTE + SETS[S_WALK0 + n].pal * 3;
  for (i = 0; i < 16; i++)
    wlut[i] = rgb(pal[i * 3] * (((M[0] * 78 / 100 + 87) & ~7) + lg[0]) / 256 * fade >> 8, pal[i * 3 + 1] * (((M[1] * 78 / 100 + 87) & ~7) + lg[1]) / 256 * fade >> 8, pal[i * 3 + 2] * (((M[2] * 78 / 100 + 87) & ~7) + lg[2]) / 256 * fade >> 8);
  {
    int32_t X = PX(wk.x);
    op(O_SHADOW, X, PY(vw.wy + 1), 22, 170, 0);
    opsplit = nops;
    walker_named = X > 50 && X < 190;
    if (n == 5) { halo(X + d * 18, PY(vw.wy - 37), 7, 0xFFD878, 30 + (se.hit * 190 >> 16)); }
    if (n == 2) steam(X + d * 9, PY(vw.wy - 37), 22, 4, 110);
    if (n == 4 && se.hit > Q(.3)) halo(X + d * 3, PY(vw.wy - 50), 8, 0xFFD6A0, se.hit * 150 >> 16);
    if (n == 3 && wk.quiet < 1500) for (i = 0; i < 7; i++) { int32_t p = (int32_t)(((uint32_t)sh.t * (13u + (hash((uint32_t)i) >> 13)) / 10u + hash((uint32_t)i + 5u) % 1000u) % 1000u); op(O_DOT, X + d * (14 + p * 11 / 1000 + (i & 1)), PY(vw.wy - 31) + p * p / 1000 * 46 / 1000, 1, 22, dim(0xBAC4C8, M[0] + 40)); }
  }
}

static void the_place(int32_t u, int32_t dt) {
  const place_t *P = &PLACES[sh.place];
  const uint8_t *pl = PLAN[sh.place][sh.plan], *pal;
  const hour_t *A = &HOURS[pl[0]], *B = &HOURS[pl[1]];
  int set = S_PLACE0 + sh.place, wx = pl[2], i, j, busy, cam, late;
  int32_t q = ramp(u, 1500, 25000), M[3], wn, ln, nn, sk[3], fade, su;
  static int32_t cam_was = -1;
  uint32_t h;
  q = ease(q) & ~1023;                       /* the hour goes in small steps, one strip at a time */
  mi.quiet = se.on ? 0 : mi.quiet + dt;
  if (base.set != set) { show(&base, set, 0); room_dirty = 1; bake_lamps(P); cam_was = -1; }
  vw.kind = 2;
  cam = sh.walker >= 0 ? 48 : CAMS[sh.place][sh.half];
  vw.cam = cam * F1;
  su = u - sh.half_at;                       /* since this view began */
  fade = (fmul(eramp(su, 0, 900), sh.out ? F1 - eramp(u, sh.out_at, 700) : F1) >> 8) & ~31;
  for (i = 0; i < 3; i++) M[i] = mixq(A->m[i], B->m[i], q);
  wn = mixq(A->w, B->w, q); ln = mixq(A->l, B->l, q) * fade >> 8; nn = mixq(A->n, B->n, q);
  night = clampi(256 - (M[0] + M[1] + M[2]) / 2, 0, 256);
  dusk = fade;
  mday = clampi(((M[0] + M[1] + M[2]) / 3 + 40) * fade >> 8, 20, 256) & ~15;
  vw.wet = PUDDLE[sh.place] && (wx == 1 || night > 60) ? PUDDLE[sh.place] : 0;
  if (cam_was != cam * 256 + vw.wet) { cam_was = cam * 256 + vw.wet; survey(); }
  late = mi.quiet > 2600;                    /* long enough. The lights know */
  pal = PALETTE + SETS[set].pal * 3;
  for (i = 0; i < 64; i++) {
    int32_t r = pal[i * 3], g = pal[i * 3 + 1], b = pal[i * 3 + 2], l = (r + g + b) / 3 * night / 4;
    int32_t k = 256 - night / 4;
    setc(i, ((r * k + l) >> 8) * M[0] / 256 * fade >> 8, ((g * k + l) >> 8) * M[1] / 256 * fade >> 8, ((b * k + l) >> 8) * M[2] / 256 * fade >> 8);
  }
  for (i = 0; i < 16; i++) {  /* the sky */
    int z = i * 3 / 15, w;
    int32_t bolt = 0;
    if (z > 2) z = 2;
    w = i * 3 * 256 / 15 - z * 256;
    if (sh.place == 5 && !se.on && mi.quiet > 5200 && mi.quiet < 5290 && i > 6) bolt = (i - 6) * 12;  /* far behind the mountains, without a sound */
    for (j = 0; j < 3; j++) {
      int32_t a = A->sky[z][j] + (A->sky[z + 1][j] - A->sky[z][j]) * w / 256, b = B->sky[z][j] + (B->sky[z + 1][j] - B->sky[z][j]) * w / 256;
      sk[j] = (mixq(a, b, q) + bolt) * fade >> 8;
    }
    setc(64 + i, sk[0], sk[1], sk[2]);
  }
  h = 5u;
  for (i = 0; i < 80; i++) MIX(h, sum3(i));
  sum_bg = h;
  for (i = 0; i < 16; i++) {  /* windows: somebody goes to bed, somebody gets up. A few answer what you play. When it is quiet they go out, one by one, and one stays */
    int v = i & 7;
    uint32_t wq = (uint32_t)u / 7u + (uint32_t)v * 370u;
    int32_t on = (int32_t)hash((uint32_t)v * 7u + shots + wq / 1000u) < wn * 220 + 1300, b = on * (wn * (200 + (int32_t)(hash((uint32_t)i + shots) >> 11)) >> 8);
    if ((ev_key & 7) == v) b += se.hit * 90 >> 16;
    if (late && v != (int)(shots & 7u) && mi.quiet > 2600 + v * 420) b = 10;
    b = clampi(b, 0, 256) & ~7;
    setc(80 + i, mixq(64 * M[0] / 256, 255, b * 256) * fade >> 8, mixq(74 * M[1] / 256, 206, b * 256) * fade >> 8, mixq(92 * M[2] / 256, 128, b * 256) * fade >> 8);
    if (i < 8) sum_w[i] = sum3(80 + i);
  }
  for (i = 0; i < 16; i++) {  /* neon. A tired tube blinks out now and then */
    int32_t b = nn;
    if (i >= 8 && i <= 10) b = (u / 220 + i) % 3 ? b * 42 / 100 : b;
    else if (i >= 12 && i <= 14) b = (int32_t)((melody_step + (uint32_t)u / 5000u) % 3u) == i - 12 ? 268 : 41;
    else if (i < 6 && (i == 0 || i > 3)) b = b * (226 + (se.hit * 40 >> 16)) >> 8;
    if ((i == 0 || i == 4 || i == 6) && hash((uint32_t)u / 1400u + (uint32_t)i + shots) < 14000u && hash((uint32_t)u / 70u) < 30000u) b = b / 5;
    if (late && i < 8 && mi.quiet > 3400 + i * 200) b = b * 60 / 256;
    b = (b & ~15) * fade >> 8;
    setc(96 + i, NEON[i * 3] * b >> 8, NEON[i * 3 + 1] * b >> 8, NEON[i * 3 + 2] * b >> 8);
    sum_n[i] = sum3(96 + i);
  }
  {  /* water, eight steps a second */
    static int32_t held;
    held += dt;
    if (held > 160) { held = 0; ex1 = (ex1 + 96 + (se.lv * 160 >> 16)) & 4095; wet_t++; }
  }
  for (i = 0; i < 16; i++) {
    int32_t p = (i * 256 - ex1) & 4095, hh = p < 2048 ? 2048 - p : p - 2048, w = (hh * hh >> 11) * hh >> 11, c[3];
    static const uint8_t D0[3] = {62, 92, 104}, L0[3] = {232, 242, 244};
    w = w * 205 >> 11;
    for (j = 0; j < 3; j++) { int32_t a = (D0[j] * M[j] * 7 / 10 >> 8) * fade / 256 + sk[j] * 19 / 100, b = (L0[j] * (M[j] * 82 / 100 + 36) >> 8) * 7 / 10 * fade / 256 + sk[j] * 3 / 10; a = a * 72 / 100; c[j] = a + (b - a) * w / 256; }
    setc(112 + i, c[0], c[1], c[2]);
  }
  sum_a = (uint32_t)ex1 ^ sum3(115) ^ sum3(120) << 8;
  for (i = 0; i < lampn; i++) {
    const lamp_t *l = &LAMPS[P->lamp + i];
    int32_t b = l->group == 0 ? ln : l->group == 1 ? ln * (218 + (se.hit * 80 >> 16)) >> 8 : (nn * ln >> 8) * (205 + (se.hit * 100 >> 16)) >> 8;
    if (l->group && hash((uint32_t)u / 1400u + (uint32_t)i * 5u + shots) < 9000u && hash((uint32_t)u / 80u) < 26000u) b /= 3;
    if (late && mi.quiet > 3000 + i * 500) b = b * 70 / 256;
    b &= ~15;
    lampc[i][0] = (uint16_t)(l->cr * b >> 8); lampc[i][1] = (uint16_t)(l->cg * b >> 8); lampc[i][2] = (uint16_t)(l->cb * b >> 8);
    sum_l[i] = (uint32_t)b;
  }
  if (night > 77 && fade > 100) {
    int n = sh.place == 5 ? 46 : 26;
    for (i = 0; i < n; i++)
      if (hash((uint32_t)i + (uint32_t)((u + i * 710) / 2600)) > 9000) op(O_SKYDOT, PW((int32_t)(hash((uint32_t)(i + sh.place * 50)) >> 8)), (int32_t)(hash((uint32_t)(i + 200 + sh.place)) * 130u >> 16), i % 5 ? 1 : 2, ((night - 60) / 7) & ~3, i % 5 ? 0xAABAE0 : 0xFFF0D2);
    if (!wx) {
      int32_t mx = cam + 24 + (int32_t)(hash((uint32_t)sh.place * 3u + shots) * 110u >> 16), my = 30 + (int32_t)(hash((uint32_t)sh.place + shots) * 26u >> 16);
      op(O_SKYHALO, PW(mx), my, 34, 128, 0xC8C8DC);
      op(O_MOON, PW(mx), my, 10, 0, dim(0xF0EAD0, fade));
      op(O_SKYDOT, PW(mx) - 4, my - 2, 4, 12, 0xB4AE98); op(O_SKYDOT, PW(mx) + 2, my + 3, 3, 9, 0xB4AE98);
    }
  }
  /* small lives */
  if (sh.place == 0 && cam > 60) steam(PW(206), PY(52), 34, 7, 120);
  if (sh.place == 2) { steam(PW(cam + 104), PY(146), 40, 9, 130); if (cam < 60) moths(PW(87), PY(86), u, 3); else moths(PW(153), PY(86), u, 3); }
  if (sh.place == 6) steam(PW(cam ? 146 : 60), PY(150), 44, 10, 130);
  if (sh.place == 1 && mi.quiet > 4000 && (mi.quiet / 170) % 19) {  /* something in the trees looks back */
    op(O_DOT, PW(cam + 14), PY(112), 2, 32, 0xD8E07A); op(O_DOT, PW(cam + 14) + 6, PY(112), 2, 32, 0xD8E07A);
  }
  if (sh.place == 5 && night > 60 && cam > 40) halo(PW(148), 10, 10 + ((u / 500) & 1), 0xFF3020, (u / 900) & 1 ? 190 : 40);
  if (sh.place == 7 && night > 60 && fade > 120) {  /* a helicopter looks for somebody. When you are silent it stops above one house */
    static int32_t hx;
    int32_t x, y, tx;
    if (!mi.quiet) hx += dt;
    x = 120 + (wob((uint32_t)hx, 160000) * 92 >> 15); y = 52 + (wob((uint32_t)hx, 330000) * 9 >> 15);
    tx = x + (mi.quiet ? 0 : wob((uint32_t)hx, 900000) * 26 >> 15);
    for (i = 1; i < 19; i++) halo(x + (tx - x) * i / 18, y + i * 5, 3 + i * 3 / 4, 0xC8DCFF, 100 - i * 4);
    op(O_DOT, x, y, 3, 32, 0xC8C8D2); op(O_DOT, x + 3, y, 2, 32, 0x5A5A64);
    if ((u / 420) & 1) halo(x - 3, y + 1, 5, 0xFF3C28, 260);
  }
  {  /* he was not there before */
    const uint8_t *F = STAND[sh.place][sh.walker >= 0 ? 0 : sh.half];
    fig_t = mi.quiet > 3100 ? fig_t + dt : 0;
    if (fig_t && sh.walker < 0 && sh.place != 3) figure(F[0], F[1], F[2], sh.place == 1 || sh.place == 7 ? 0x07070B : 0x0C0A10);
  }
  busy = movers(dt);
  if (sh.place == 3 && sh.walker < 0) busy += lantern(dt);
  if (ROAD[sh.place][0]) busy += road(dt);
  if (sh.walker >= 0) { walk(u, dt, M, fade); busy += wk.in == 1; }
  if (wx == 1) {
    vw.rain = 8;
    for (i = 0; i < 9; i++) op(O_DOT, (int32_t)(hash((uint32_t)(i * 3 + u / 130)) * 240u >> 16), PY(vw.wet ? vw.wet : 140) + (int32_t)(hash((uint32_t)(i + u / 130)) * 30u >> 16), (u / 65 & 1) + 1, 18, 0xBECCDE);
  }
  if (wx == 2 || sh.place == 1) { vw.mist = u / 130 + 1; vw.mistc = (uint32_t)(wx == 2 ? 112 : 119) << 24 | (uint32_t)(sk[0] & 0xF8) << 16 | (uint32_t)(sk[1] & 0xF8) << 8 | (uint32_t)(sk[2] & 0xF8); }
  /* who comes, and when. Never two at a time, and nothing starts when the view is about to change */
  if (!busy && !sh.out && sh.walker < 0 && su > 1800 && su < 4200) {
    int d = hash(shots + (uint32_t)sh.half * 5u) & 1 ? 1 : -1, r = (int)(hash(shots * 7u + (uint32_t)sh.half) % 10u);
    if (sh.place == 3) { lt.on = 1; lt.x = vw.cam - 8 * F1; lt.held = 0; }
    else if (ROAD[sh.place][0]) {
      if (sh.place == 5 && r < 4) send_(M_WEED, d, Q(26));
      else { lt.on = (uint8_t)(1 + sh.half); lt.p = sh.half ? Q(1.38) : 0; lt.v = 0; lt.held = 0; }
    } else if (r < 3 && sh.place != 7 && sh.place != 4) send_(M_CAT, d, Q(30));
    else send_(r & 1 ? M_WAGON : M_SEDAN, d, Q(37));
  } else if (!busy && !sh.out && sh.walker < 0 && su > 10800 && su < 10950 && CAR_Y[sh.place]) send_(M_SEDAN, hash(shots + 3u) & 1 ? 1 : -1, Q(37));
  /* the view changes only when the street is empty. After forty seconds the picture goes dark all the same */
  if (!sh.out && (sh.walker >= 0 ? wk.in == 2 : su > sh.dur && !busy)) { sh.out = 1; sh.out_at = u; }
  if (!sh.out && su > 40000 && sh.walker < 0) { sh.out = 1; sh.out_at = u; }
  if (!sh.out && su > 70000) { sh.out = 1; sh.out_at = u; }
  if (sh.out && u - sh.out_at > 800) {
    if (sh.walker >= 0 || sh.half) sh.out = 2;
    else { sh.half = 1; sh.out = 0; sh.half_at = u; for (i = 0; i < 3; i++) mo[i].on = 0; lt.on = 0; }
  }
}

/* ---- who comes next */
static void scene_start(void) {
  static const mind_t M0 = {0, 0, 0, 0, 9000, 3000, F1, 0};
  int i;
  mi = M0;
  ex1 = 0;
  wk.in = 0;
  sh.t0 = millis();
  sh.t = 0;
  shots++;
  sh.plan = (uint8_t)(shots % 3u);
  sh.flip = (uint8_t)(shots >> 1 & 1u);
  sh.dur = sh.who >= 0 ? 240000 : 13500;  /* 0.4: four minutes, a room needs time */
  sh.half = sh.out = 0;
  sh.half_at = sh.out_at = 0;
  if (sh.who >= 0) { base.set = -1; night_open(sh.who); }
  for (i = 0; i < 3; i++) mo[i].on = 0;
  lt.on = 0; fig_t = 0;
}
#define NIGHTS 13
static int last;
static void go_who(int w) { last = w; sh.who = (int16_t)w; sh.walker = -1; stay = 0; scene_start(); }
static void go_place(int p, int w) { sh.who = (int16_t)(NIGHTS + p); sh.place = (int16_t)p; sh.walker = (int16_t)w; scene_start(); }
static void go_next(void) {  /* the night, then two or three places where he may be out walking, then the night somewhere else */
  stay++;
  if (sh.who < NIGHTS) { go_place((int)(hash(shots) & 7u), -1); return; }
  if (stay % 4u) { go_place((sh.place + 1 + (int)(hash(shots) % 6u)) & 7, sh.walker >= 0 ? -1 : 0); return; }
  go_who((last + 1) % NIGHTS);
}
static void picture_begin(uint32_t now) {  /* a new picture: listens, thinks, and lists what is to be drawn */
  int32_t dt, t = (int32_t)(now - sh.t0), pk = au_peak;
  if (sh.who >= 0 ? t > sh.dur && (se.on ? !todo : nquiet > 45000) : sh.out == 2) {  /* never while the silence is at work */ go_next(); t = 0; }
  dt = clampi(t - sh.t, 0, 120);
  sh.t = t;
  au_peak = 0;
  pk = pk * 6 / 5;  /* .6 of it, Q16 */
  se.lv += (pk - se.lv) * clampi(dt, 1, 100) / (pk > se.lv ? 100 : 230);
  se.hit -= se.hit * clampi(dt, 1, 200) / 250; se.kick -= se.kick * clampi(dt, 1, 200) / 220;
  if (ev_hit) { if (ev_hit * 257 > se.hit) se.hit = ev_hit * 257; ev_hit = 0; }
  if (ev_kick) { se.kick = F1; ev_kick = 0; }
  se.on = hands;  /* 0.5: a chord that lies there is not somebody. The silence begins a while after the last touch */
  nops = 0;
  dusk = 256;
  vw.walker = -1; vw.wet = 0; vw.rain = 0; vw.mist = 0; vw.mistc = 0; opsplit = -1;
  walker_named = 0;
  the_night(dt);
  if (opsplit < 0) opsplit = nops;
  picn++;
  add_up();
}
