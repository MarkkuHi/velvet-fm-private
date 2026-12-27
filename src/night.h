/* THE NIGHT: views that are worked out, not stored. Whole numbers only. Lengths in 1024ths of a metre, light in 1024ths.
 * A view is 240 x 240 numbers in big[]: 16 ramps (what, or whose light) of 16 levels. The light itself is in the palette, so a
 * lamp can die, or a chord turn the light cold, without the view being worked out again. A strip is worked out when it is to be
 * drawn and its bit in todo is set. A new scene: its rows, its clock, a line in night_rows and in the_night, a name in main.c. */
#define M_(x) ((int32_t)((x) * 1024 + ((x) < 0 ? -0.5 : 0.5)))  /* only ever used on constants: worked out by the compiler */
#define RAD 667544u                          /* sinq(x * RAD): the sine of x radians, x in 1024ths */
static uint16_t sq15[258];                   /* the root of the light, 15 levels in 1024ths */
static int32_t mood, nquiet, nclock;         /* mood -1024 minor .. 1024 major */

static uint32_t isq(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static int32_t absi(int32_t v) { return v < 0 ? -v : v; }
static int32_t m10(int32_t a, int32_t b) { return (a * b) >> 10; }
static int32_t mx10(int32_t a, int32_t b, int32_t q) { return a + (((b - a) * q) >> 10); }
static int32_t ss10(int32_t a, int32_t b, int32_t v) { v = clampi((v - a) * 1024 / (b - a), 0, 1024); return ((v * v >> 10) * (3072 - 2 * v)) >> 10; }
static int32_t h10(int32_t n) { return (int32_t)(hash((uint32_t)n) >> 6); }
static int32_t h2(int32_t a, int32_t b) { return (int32_t)(hash((uint32_t)a * 7919u + (uint32_t)b * 104729u) >> 6); }
static int32_t nz(int32_t x) { int32_t i = x >> 10, f = x & 1023; f = ((f * f >> 10) * (3072 - 2 * f)) >> 10; return mx10(h10(i), h10(i + 1), f); }
static int32_t sn10(int32_t x) { return sinq((uint32_t)x * RAD) >> 5; }
static const uint8_t B8[64] = {0,32,8,40,2,34,10,42,48,16,56,24,50,18,58,26,12,44,4,36,14,46,6,38,60,28,52,20,62,30,54,22,3,35,11,43,1,33,9,41,51,19,59,27,49,17,57,25,15,47,7,39,13,45,5,37,63,31,55,23,61,29,53,21};
static inline int32_t by8(int x, int y) { return B8[(y & 7) * 8 + (x & 7)] * 16 + 8; }
static inline int nlev(int32_t l, int x, int y) { l = l <= 0 ? 0 : l > 1024 ? 1024 : l; l = (sq15[l >> 2] + by8(x, y)) >> 10; return l > 15 ? 15 : (int)l; }
static inline void nput(int x, int y, int ramp_, int32_t l) { big[y * 240 + x] = (uint8_t)(ramp_ << 4 | nlev(l, x, y)); }
/* a ramp: colour c, what is left in the dark a (both 0..255), how much light b and how white it gets, 256 = 1 */
static void nramp(int i, const int32_t *c, const int32_t *a, int32_t b, int32_t white) {
  int l, k;
  for (l = 0; l < 16; l++) {
    int32_t q = l * l * 1024 / 225, v = q * b >> 8, w = (q * q >> 10) * b / 256 * white >> 8, o[3];
    for (k = 0; k < 3; k++) o[k] = (c[k] * v >> 10) + (w * (255 - c[k]) >> 10) + (a[k] * (4 + l) / 19);
    npal[i * 16 + l] = rgb(o[0], o[1], o[2]);
  }
}

/* the man with the case. u across, v down, 1024 = his height. 0: not him, else how much light he takes */
static int32_t him(int32_t u, int32_t v, int seen) {
  int32_t a = absi(u), w = 0, s = 307;
  if (v < 138) {
    int32_t q = (v - 70) * 1024 / 70;
    w = 44 * (int32_t)isq((uint32_t)clampi(1048576 - q * q, 0, 1048576)) >> 10;
    s = v < 41 + a * 4 / 10 ? 164 : seen ? 1024 : 205;
    if (seen && v > 59 && v < 72 && a > 9 && a < 28) s = 122;
  } else if (v < 169) { w = 28; s = seen ? 717 : 307; }
  else if (v < 573) {
    w = v < 220 ? 46 + (v - 169) * 69 / 51 : v < 512 ? 115 + (v - 220) * 10 / 292 : 87;
    if (v > 246 && v < 512 && a > 81 && a < 89) s = 122;                                             /* the sleeve */
    if (seen && v < 338 && a < (338 - v) / 5) s = a < 9 && v > 189 ? 50 : 870;                       /* shirt and tie */
    if (v > 502 && v < 543 && a > 89 && a < 123) { w = 123; s = 819; }                               /* hands */
  } else if (v < 993) { if (a < 8 + (v - 573) / 50) return 0; w = 87 - (v - 573) * 13 / 420; s = 225; }
  else { if (a < 15) return 0; w = 87; s = 102; }
  if (a < w) { s = s * (1024 - 563 * (a * 1024 / w) / 1024 * (a * 1024 / w) / 1024) >> 10; return (u < 0 ? s : s * 7 / 10) + 1; }
  if (u > 77 && u < 241 && v > 568 && v < 707) return v < 584 || u < 87 || u > 230 ? 430 : 266;     /* the case */
  if (u > 118 && u < 190 && v > 543 && v < 574 && (v < 551 || u < 125 || u > 182)) return 307;
  return 0;
}

/* ==== THE ROAD: a wide picture. A forest road, your own headlights, and somebody ahead who never gets nearer */
#define RY0 60
#define RY1 180
#define FOC 150                              /* pixels a metre, one metre away */
enum { R_SKY, R_ROAD, R_LINE, R_TREE, R_GRASS, R_RED, R_SKIN, R_SUIT };
static struct { int32_t pos, v, bend, lamp, ms, mx; int hor, stage, see, brake, ahead, shut; } rd;
static uint16_t bprof[130];                  /* the beam across: 1 / (1 + q^2)^2 for q 0..8 */
static int32_t beam_z(int32_t z) { int32_t zz = mulq(z, z, 10); return z < M_(1.8) ? 0 : (int32_t)((uint32_t)ss10(M_(1.8), M_(7), z) * 1024u / (uint32_t)(1024 + zz / 455)); }
static int32_t beam(int32_t x, int32_t z) { int32_t w = 1638 + z * 3 / 10, q = absi(x) * 16 / w; return q > 127 ? 0 : bprof[q] * beam_z(z) >> 10; }
static int32_t bend_x(int32_t z) { return mulq(mulq(z, z, 10), rd.bend, 21); }   /* how far the road has turned away */
static void road_things(int y0, int y1) {    /* what stands along the road, the far ones first */
  int i, i0 = rd.pos / M_(2.6) + 1, x, y, j, d;
  int32_t z, lat, b;
  for (i = i0 + 23; i >= i0; i--) {
    int side = h10(i * 3 + 1) > 512 ? 1 : -1, x0, x1, yb;
    int32_t rad = 102 + h10(i * 7) * 17 / 100, sx, sw;
    z = i * M_(2.6) - rd.pos + h10(i) * 3 / 2;
    if (z < M_(2.2)) continue;
    lat = (side > 0 ? M_(3.4) + h10(i * 5) * 9 : -M_(7) - h10(i * 5) * 9) + bend_x(z);
    if (absi(lat) / 8 > z) continue;
    sx = 120 * 16 + lat * (FOC * 16 / 8) / (z / 8); sw = rad * FOC * 16 / z;                           /* in 16ths of a pixel */
    b = beam(lat * 62 / 100, z) * 118 / 100;
    x0 = (int)((sx - sw) >> 4); x1 = (int)((sx + sw) >> 4) + 1; yb = rd.hor + 1280 * FOC / z;
    for (x = x0 < 0 ? 0 : x0; x < x1 && x < 240; x++) {
      int32_t u = (x * 16 + 8 - sx) * 1024 / (sw + 8), c = u + side * 358, bc;
      c = 1024 - 819 * (c * c >> 10) / 1024; if (c < 61) c = 61;
      bc = b * c >> 10;
      for (y = y0; y < yb && y < y1; y++) {
        int32_t h = (yb - y) * z / FOC;
        nput(x, y, R_TREE, bc < 4 ? 4 : bc * (563 + h2((u * 4 >> 10) + i * 31, h * 2253 >> 20) * 6 / 10) / (1024 + (h * h >> 10) / 10) + 4);
      }
    }
    if (z < M_(26) && sw > 16) for (j = 0; j < 5; j++) {  /* thin dead branches */
      int32_t h = M_(1.7) + j * 635 + h10(i * 11 + j) * 4 / 10, L = (512 + h10(i * 17 + j) * 11 / 10) * FOC / z, q;
      d = h10(i * 13 + j) > 512 ? 1 : -1;
      for (q = 0; q < L; q++) {
        x = (int)((sx + d * (sw + q * 16)) >> 4); y = yb - (int)(h * FOC / z) + (int)(q * 22 / 100) - (int)(sn10(q * 307 + j * 1024) >> 10);
        if (x >= 0 && x < 240 && y >= y0 && y < y1) nput(x, y, R_TREE, b * (L - q) / L / 2);
      }
    }
  }
  for (i = rd.pos / M_(22) + 3; i > rd.pos / M_(22); i--) {  /* posts with a reflector */
    int sx, w, yb, h;
    z = i * M_(22) - rd.pos;
    if (z < M_(2.4)) continue;
    lat = M_(2.35) + bend_x(z);
    sx = 120 + lat * (FOC / 2) / (z / 2); w = 51 * FOC / z; yb = rd.hor + 1280 * FOC / z; h = 973 * FOC / z; b = beam(lat * 7 / 10, z);
    for (y = yb - h < y0 ? y0 : yb - h; y < yb && y < y1; y++)
      for (x = sx - w; x <= sx + w; x++) if ((unsigned)x < 240u) nput(x, y, R_LINE, y > yb - h * 86 / 100 && y < yb - h * 66 / 100 ? b * 6 + 150 : b * 11 / 10);
  }
}
static void road_rows(int y0, int y1) {
  int x, y;
  int32_t z;
  for (y = y0; y < y1; y++) if (y < RY0 || y >= RY1) for (x = 0; x < 240; x++) big[y * 240 + x] = 0xF0;
  if (y0 < RY0) y0 = RY0;
  if (y1 > RY1) y1 = RY1;
  if (y0 >= y1) return;
  if (y0 < rd.hor) for (x = 0; x < 240; x++) {  /* the sky, and the edge of the forest */
    int32_t wx = x * 1024 + rd.bend * 9, c = nz(wx * 22 / 100);
    int tree = rd.hor - 26 - (int)((nz(wx * 7 / 100) * 12 + nz(wx * 31 / 100) * 9) >> 10) - (int)(wx >> 10 & 1);
    for (y = y0; y < y1 && y < rd.hor; y++)
      if (y < tree) nput(x, y, R_SKY, h2(wx >> 11, y) > 1021 ? 768 : 72 + (y - RY0) * 46 / 10);
      else nput(x, y, R_SKY, ((y - tree) * c / 780) + 49 * (26 - (rd.hor - y)) / 26 * ((26 - (rd.hor - y)) > 0));
  }
  for (y = y0 < rd.hor ? rd.hor : y0; y < y1; y++) {  /* the ground */
    int32_t pm, off, s, si, sg, l16, lat, bz, w, dq, qx, fog, crack, cw, lw;
    int dash;
    z = 1920000 / ((y - rd.hor) * 10 + 6);
    if (z > M_(90)) z = M_(90);
    pm = (z << 6) / FOC; off = bend_x(z); s = rd.pos + z; si = s * 26 / 10 >> 10; sg = s * 5 >> 10;
    dash = s % M_(9) < M_(3.4);
    fog = ss10(M_(18), M_(70), z) / 10; bz = beam_z(z); w = 1638 + z * 3 / 10;
    l16 = -pm * 239 / 2; dq = pm * 1024 / w; qx = -dq * 239 / 2;            /* qx: across the beam, 16 = one width, 12 more bits */
    crack = h2(s * 21 / 100 >> 10, 5) > 737 ? (nz(s * 8 / 10) * 16 / 10) : -99999; cw = 36 + (pm >> 6); lw = pm * 3 / 10 >> 6;
    for (x = 0; x < 240; x++, l16 += pm, qx += dq) {
      int32_t q = absi(qx) >> 12, l = q > 127 ? 0 : bprof[q] * bz >> 10, r, n;
      int m;
      lat = l16 >> 6; r = lat - off;
      if (r > -M_(5.2) && r < M_(1.75)) {
        m = R_ROAD;
        if (l > 5) {
          n = z < M_(28) ? h2(r * 9 >> 10, si) : 512;
          if ((dash && absi(r + M_(1.75)) < 72 + lw) || absi(r - M_(1.55)) < 56 + lw || absi(r + M_(5)) < 56 + lw) { m = R_LINE; l = l * (870 + n * 5 / 10) >> 10; }
          else {
            int32_t t1 = absi(r + 870), t2 = absi(r - 870);
            l = l * (348 + n / 5) >> 10;
            if (t1 < 307 || t2 < 307) l = l * 84 / 100;                       /* worn by wheels */
            if (absi(r + crack) < cw) l = l * 45 / 100;                       /* mended cracks */
          }
        }
      } else { m = R_GRASS; if (l > 5) l = l * (307 + (h2(r * 6 >> 10, sg) * h2(r * 2 >> 10, si) >> 10) * 65 / 100) >> 10; }
      nput(x, y, m, l + fog);
    }
  }
  road_things(y0, y1);
  if (rd.ahead) {  /* the car ahead: two red lamps. They brake when you do */
    int32_t lat, sx, sy2, gap;
    int d, X, Y;
    z = M_(44) + sn10(rd.pos * 12 / 1000) * 14;
    lat = bend_x(z); sx = 120 + lat * FOC / z; sy2 = rd.hor + 512 * FOC / z; gap = 696 * FOC / z;
    for (d = -1; d < 2; d += 2)
      for (y = -6; y < 7; y++) for (x = -6; x < 7; x++) {
        int32_t e = x * x + y * y, g = e < 2 ? 1024 : (1024 - (int32_t)isq((uint32_t)e << 20) * 10 / 65) * (rd.brake ? 43 : 16) / 100;
        X = (int)(sx + d * gap) + x; Y = (int)sy2 + y;
        if ((unsigned)X < 240u && Y >= y0 && Y < y1 && g > 20 && (e < 2 || g > by8(X, Y) / 2)) nput(X, Y, R_RED, g);
      }
  }
  if (rd.see && rd.ms - rd.pos > M_(1.6)) {  /* him */
    int32_t lat, h, sx, b, yb;
    z = rd.ms - rd.pos; lat = rd.mx + bend_x(z); h = M_(1.84) * FOC / z; sx = 120 + lat * FOC / z; yb = rd.hor + 1280 * FOC / z; b = 358 + beam(lat / 2, z) * 9 / 10;
    for (y = yb - h < y0 ? y0 : yb - h; y < yb && y < y1; y++) {
      int32_t v = 1024 - ((yb - y) * 1024 - 512) / h;
      for (x = sx - h * 3 / 10; x < sx + h * 3 / 10; x++) if ((unsigned)x < 240u) { int32_t a = him(((x - sx) * 1024 + 512) / h, v, !rd.shut); if (a) nput(x, y, v < 138 || a > 614 ? R_SKIN : R_SUIT, a * b >> 10); }
    }
  }
}
static void road_clock(int32_t dt) {
  static const int32_t C[7][3] = {{77, 102, 184}, {158, 158, 168}, {255, 237, 189}, {184, 153, 117}, {128, 148, 71}, {255, 15, 8}, {255, 194, 153}}, Z0[3] = {0, 0, 0}, NT[3] = {5, 8, 15};
  int32_t h = clampi(dt, 0, 120), want = se.on ? M_(11) + (G.bpm - 40) * M_(13) / 60 : 0, on = 1024, q = nquiet, c = (mood + 1024) / 2, b, L[3], t[3], a[3];
  int st = q > 14600 ? 2 : q > 6600 ? 1 : 0, i, j, hor, was = rd.see * 2 + rd.shut, ah;
  rd.v += (want - rd.v) * h / (h + (se.on ? 1250 : 1330));
  if (!se.on && rd.v < 200) rd.v = 0;
  rd.pos = (rd.pos + rd.v * h / 1000) & 0x1FFFFFFF;
  /* the silence: the lamps fail, and when they come back he is there. Then once more, and he is nearer */
  if (q > 5000 && q < 5500) on = hash((uint32_t)nclock / 70u) > 32768u ? 922 : 102;
  if ((q >= 5500 && q < 7000) || (q >= 13400 && q < 15000)) on = 0;
  if (st > rd.stage) { rd.ms = rd.pos + (st == 1 ? M_(8.2) : M_(4.6)); rd.mx = st == 1 ? M_(1.5) : M_(1.15); rd.see = 1; was = -1; }
  rd.stage = st;
  if (rd.ms < rd.pos + 1024) rd.see = 0;
  rd.shut = rd.see && nclock % 6400 < 130;
  rd.lamp += (on - rd.lamp) * (on < rd.lamp ? 9 : 5) / 10;
  if (absi(on - rd.lamp) < 12) rd.lamp = on;
  rd.bend = (sinq((uint32_t)rd.pos * 7343u) * 6 + sinq((uint32_t)rd.pos * 2870u + 1367000000u) * 7) * 100 / 3289;  /* metres to the side for a metre squared, 2^20 */
  hor = 106 + (rd.v > 2048 ? (int)((se.kick * 14 / 10 + nz(rd.pos * 7 / 10) * 51) >> 16) : 0);
  ah = q < 9000 && h10(rd.pos / M_(260) + 3) > 256;
  if (rd.v || hor != rd.hor || was != rd.see * 2 + rd.shut || ah != rd.ahead || rd.brake != !se.on) { todo |= 0xFCu; nver++; }
  rd.hor = hor; rd.ahead = ah; rd.brake = !se.on;
  b = rd.lamp * 448 >> 10; b = (b + (b * (se.kick >> 8) >> 10)) & ~7;
  L[0] = mx10(184, 256, c); L[1] = mx10(220, 205, c); L[2] = mx10(256, 128, c);  /* cold in minor, warm in major */
  a[0] = mx10(51, 107, c); a[1] = mx10(77, 56, c); a[2] = mx10(158, 107, c);
  nramp(R_SKY, a, NT, 280, 100); nramp(R_RED, C[5], Z0, 256, 90);
  for (i = 1; i < 7; i++) if (i != R_RED) { for (j = 0; j < 3; j++) t[j] = C[i][j] * L[j] >> 8; nramp(i, t, NT, b * 5 / 4, 64); }
  t[0] = 133 * L[0] >> 8; t[1] = 138 * L[1] >> 8; t[2] = 148 * L[2] >> 8;
  nramp(R_SUIT, t, Z0, b * 11 / 10, 0); nramp(15, Z0, Z0, 0, 0);
}

/* ==== THE CORRIDOR: a ray for each point, once. After that only the palette moves. Whose light: 0-2 the lamps, near to far, 3 the
 * open doors. What: wall, wood, carpet, pale */
#define HX 1331                              /* half the width */
#define EYE 1454
#define DZ 3482                              /* from door to door */
#define CEIL 2714
enum { K_WALL, K_WOOD, K_RUG, K_PALE };
static struct { int32_t blink, cut, walk, z[4]; int base, n, id[4], man, stage; } co;
static int is_open(int id) { int i; for (i = 0; i < co.n; i++) if (co.id[i] == id) return 1; return 0; }
static uint8_t corr(int px, int py) {
  int32_t a2 = 2 * px - 239, b2 = 2 * (112 - py), t = M_(31), tw = HX * 410 / absi(a2), tv = b2 > 0 ? (CEIL - EYE) * 410 / b2 : b2 < 0 ? EYE * 410 / -b2 : 99999999, X, Y, Z, pix, a = 1024, L[4] = {0, 0, 0, 0}, sum, pick, r2, c, g;
  int kind = 0, side = a2 > 0, m = K_WALL, i, j, s, z;
  if (tw < t) { t = tw; kind = 1; }
  if (tv < t) { t = tv; kind = b2 > 0 ? 2 : 3; }
  X = a2 * t / 410; Y = EYE + b2 * t / 410; Z = t; pix = t / 205;
  if (kind == 1) {
    int32_t d, e;
    int id;
    j = Z / DZ; d = Z - j * DZ - DZ / 2; e = absi(d); id = (co.base + j) * 2 + side;
    if (e < M_(.47) && Y < M_(2.08) && j < 9) {
      int32_t u = (d + 481) * 1024 / 963, v = Y * 1024 / 2130, ed = 1024;
      if (is_open(id)) {  /* into the room: its walls, the end of a bed, a lamp */
        int32_t zc = j * DZ + DZ / 2, t2 = (HX + M_(3.2)) * 410 / absi(a2), t3 = zc + 1536, y2, x2, z2, al, lx, l, tf = b2 < 0 ? EYE * 410 / -b2 : 99999999;
        int end = t3 < t2;
        if (end) t2 = t3;
        if (tf < t2) { t2 = tf; end = 2; }
        y2 = EYE + b2 * t2 / 410; x2 = absi(a2) * t2 / 410 - HX; z2 = t2 - zc; lx = clampi(x2 - 1536, -8000, 8000);
        l = clampi(y2 - 1331, -8000, 8000);
        l = (end == 2 ? 307 : 635) * 1024 / (461 + (lx * lx >> 11) + (l * l >> 10) * 4 / 10);
        m = end == 2 ? K_RUG : K_PALE;
        if (end != 2) {
          al = ((end ? x2 : z2) * 4) & 1023;
          if (al < 123) l = l * 8 / 10;
          if (y2 < 143) { l = l * 4 / 10; m = K_WOOD; }
          if (end && absi(lx) < 133 - (y2 - 1331) / 4 && absi(y2 - 1331) < 143) l = 1024;
          else if (end && y2 < 635 && x2 > 512) { l = l * 35 / 100; m = K_RUG; }
        }
        return (uint8_t)((12 + m) << 4 | nlev(l, px, py));
      }
      m = K_WOOD; a = 819;
      if (u > 143 && u < 881 && ((v > 92 && v < 430) || (v > 512 && v < 952))) {
        a = 635; ed = u < 184 || v > 927 || (v > 404 && v < 430) ? 461 : u > 840 || v < 118 || (v > 512 && v < 538) ? 1536 : 1024;
      }
      a = (a * ed >> 10) * (870 + nz(d * 26 + sn10(Y * 2) * 12 / 10 + id * 9216) / 4) >> 10;
      if (e > M_(.445)) a = 154;
      u = d - 379; v = Y - 1024;
      if (u * u + v * v < 1678) { m = K_PALE; a = 1229; }
      if (e < 77 && absi(Y - 1659) < 51) { m = K_PALE; a = e < 56 && absi(Y - 1659) < 31 && h2(d * 40 >> 10, id) > 461 ? 256 : 973; }  /* the number, never quite to be read */
    } else if (e < M_(.58) && Y < M_(2.2) && j < 9) { m = K_WOOD; a = e > 573 || e < 502 ? 512 : 1178; }
    else if (Y < 164) { m = K_WOOD; a = Y > 143 ? 1434 : 819; }
    else if (Y < 942) { m = K_WOOD; g = (Z * 3) & 1023; a = Y > 891 ? 1382 : Y > 870 ? 307 : g < 61 ? 358 : g > 123 && g < 164 ? 1331 : 819 + nz(Z * 40) * 15 / 100; }
    else {  /* the wallpaper: tall reeds with a seed head */
      int32_t r, stem, leaf;
      g = Z * 2406 >> 10; c = (g & 1023) - 512; r = ((Y * 2150 >> 10) + (g >> 10 & 1) * 512) & 1023;
      stem = absi(c - (sinq((uint32_t)r << 22) * 102 >> 15)); leaf = absi(absi(c) - (sinq((uint32_t)r << 21) * 205 >> 15));
      a = 635;
      if (stem < 36 + pix) a = 1075; else if (r > 256 && r < 819 && leaf < 36 + pix) a = 942;
      if (c * c * 5 + (r - 512) * (r - 512) * 9 < 52429) a = 1382;
      if (Y > M_(2.5)) { m = K_WOOD; a = Y > 2683 || Y < 2580 ? 512 : 1126; }
    }
  } else if (kind == 2) { m = K_PALE; a = absi(X) > 1229 ? 563 : absi(Z % DZ - DZ / 2) < 102 ? 307 : 430; }
  else if (kind == 3) {
    m = K_RUG;
    if (absi(X) > 973) { m = K_WOOD; a = ((X * 11) & 1023) < 102 ? 307 : 768; }
    else if (absi(X) > 881) a = absi(X) > 952 || absi(X) < 901 ? 512 : 1536;
    else {
      int32_t u, v, r;
      g = (X * 2386 >> 10) + 512; r = Z * 3 / 2 + (g >> 10 & 1) * 512; u = (g & 1023) - 512; v = (r & 1023) - 512;
      r = (int32_t)isq((uint32_t)(u * u * 16 / 10 + v * v));
      a = r < 113 ? 1638 : r < 195 ? 461 : r < 369 ? 1075 : r < 420 ? 1741 : 614;
      a = mx10(a, 973, clampi(pix * 22, 0, 1024)) * (819 + h2(px, py) * 4 / 10) >> 10;
    }
  } else {
    a = 717;
    if (Y < 942) { m = K_WOOD; a = 819; }
    if (absi(X) < 512 && Y < 2150) { m = K_WOOD; a = absi(X) > 451 || Y > 2089 ? 1229 : 512; }
    if (absi(X) < 451 && Y > 2212 && Y < 2478) return (uint8_t)((12 + K_PALE) << 4 | nlev(512, px, py));  /* the light above the last door */
  }
  for (j = clampi((Z - M_(5)) / DZ - 1, 0, 8); j < 9; j++) {  /* the lamps between the doors, on both walls */
    int32_t d = (j + 1) * DZ - Z;
    if (d > M_(5)) break;
    if (d < -M_(5)) continue;
    for (s = -1; s < 2; s += 2) {
      int32_t vx = s * 1126 - X, vy = 1905 - Y, r;
      r2 = ((vx * vx + vy * vy + d * d) >> 10) + 31; r = (int32_t)isq((uint32_t)r2 << 10);
      c = kind == 1 ? (side ? -vx : vx) : kind == 2 ? -vy : kind == 3 ? vy : -d;
      c = c < 0 ? 0 : c * 1024 / r;
      g = (102 + c) * 1024 / (r2 + 256);
      if (kind == 1 && vy > 0 && vy * 1024 / r > 870) g = g * 7 / 10;
      L[j < 1 ? 0 : j < 3 ? 1 : 2] += g >> 1;
    }
  }
  for (i = 0; i < co.n; i++) {  /* what falls out of the open doors */
    int32_t lx, lz, q, yy, zz, vx, vy, vz;
    j = (co.id[i] >> 1) - co.base; s = co.id[i] & 1 ? 1 : -1;
    if (j < 0 || j > 8 || (kind == 1 && side == (s > 0))) continue;
    lx = s * (HX + 1946); lz = j * DZ + DZ / 2 + 358; vz = lz - Z;
    if (absi(vz) > M_(9)) continue;
    vx = lx - X; vy = 1997 - Y;
    q = (s * HX - X) * 1024 / vx; yy = Y + m10(vy, q); zz = absi(Z + m10(vz, q) - j * DZ - DZ / 2);
    if (yy >= 2150 || zz >= 553) continue;
    r2 = (vx * vx + vy * vy + vz * vz) >> 10;
    c = kind == 1 ? (side ? -vx : vx) : kind == 2 ? -vy : kind == 3 ? vy : -vz;
    if (c > 0) L[3] += m10(m10((c * 1024 / (int32_t)isq((uint32_t)r2 << 10) + 154) * 9 * 1024 / (r2 + 410), ss10(553, 389, zz)), ss10(2150, 1997, yy));
  }
  sum = L[0] + L[1] + L[2] + L[3];
  pick = by8(px + 3, py + 5) * clampi(sum, 0, 100000) >> 10;
  for (z = 0; z < 3 && pick > L[z]; z++) pick -= L[z];
  sum = clampi(sum, 0, 8192) * a / 1280;
  return (uint8_t)((z * 4 + m) << 4 | nlev(sum * (1024 - ((px - 120) * (px - 120) + (py - 112) * (py - 112)) / 51) >> 10, px, py));
}
static void lampshade(int j, int s, int y0, int y1) {
  int32_t k = 214958080 / ((j + 1) * DZ), cx = 120 + (s * 1157 * k >> 20), cy = 112 - (389 * k >> 20);  /* k: pixels a metre */
  int zo = j < 1 ? 0 : j < 3 ? 1 : 2, R = (int)(k * 6 / 10 >> 10) + 2, x, y, X, Y;
  for (Y = cy - R < y0 ? y0 : cy - R; Y <= cy + R && Y < y1; Y++)
    for (x = -R; x <= R; x++) {
      int32_t u = x * 1048576 / k, v, w, g;
      uint8_t *d;
      X = cx + x; y = Y - cy;
      if ((unsigned)X >= 240u) continue;
      v = -y * 1048576 / k; w = 77 - v * 28 / 100; d = &big[Y * 240 + X];
      if (v > -92 && v < 113 && absi(u) < w) *d = (uint8_t)((zo * 4 + K_PALE) << 4 | nlev(1024 - 461 * absi(u) / w * (v + 307) / 1024, X, Y));
      else if (v > -246 && v <= -92 && absi(u - s * 31) < 18 + 419430 / k) *d = (uint8_t)((zo * 4 + K_WOOD) << 4 | nlev(512, X, Y));
      else {
        g = 1024 - (int32_t)isq((uint32_t)(u * u + v * v)) * 10 / 6;
        if (g > 0 && (g * g >> 11) > by8(X + 1, Y + 6) && *d >> 6 != 3) { int l = (*d & 15) + 2; *d = (uint8_t)((zo * 4 + (*d >> 4 & 3)) << 4 | (l > 15 ? 15 : l)); }
      }
    }
}
static void corr_rows(int y0, int y1) {
  int x, y, i;
  for (y = y0; y < y1; y++) for (x = 0; x < 240; x++) big[y * 240 + x] = corr(x, y);
  for (i = 8; i >= 0; i--) { lampshade(i, -1, y0, y1); lampshade(i, 1, y0, y1); }
  if (co.man) {  /* the light of the open door on one side of him */
    int32_t z = co.man > 1 ? M_(3) : DZ * 3 / 2 + 307, h = M_(1.84) * 205 / z, sx = co.man > 1 ? 128 : 120, yb = 112 + EYE * 205 / z;
    int s = 1;
    for (i = 0; i < co.n; i++) if (co.id[i] >> 1 == co.base + 1) s = co.id[i] & 1 ? 1 : -1;
    for (y = yb - h < y0 ? y0 : yb - h; y < yb && y < y1; y++) {
      int32_t v = 1024 - ((yb - y) * 1024 - 512) / h;
      for (x = sx - h * 3 / 10; x < sx + h * 3 / 10; x++) if ((unsigned)x < 240u) {
        int32_t u = ((x - sx) * 1024 + 512) / h, a = him(u, v, co.man > 1), rim = ss10(-20, 102, u * s);
        if (a) big[y * 240 + x] = (uint8_t)((12 + (v < 138 || a > 563 ? K_PALE : K_WALL)) << 4 | nlev(co.man > 1 ? a * (225 + rim * 6 / 10) >> 10 : (a * (307 + rim * 7 / 10) >> 10) + rim * 12 / 100, x, y));
      }
    }
  }
}
static void corr_new(int32_t dark) { co.blink = dark; todo = 0x3FF; nver++; }
static void open_one(int slot) {
  int i, id = (co.base + (slot ? slot : 1 + (co.n + co.base) % 3)) * 2 + (int)(hash((uint32_t)nclock + (uint32_t)co.base) & 1u);
  for (i = 0; i < 6 && is_open(id); i++) id++;
  if (co.n == 4) { for (i = 0; i < 3; i++) co.id[i] = co.id[i + 1]; co.n = 3; }
  co.id[co.n++] = id;
}
static void corr_clock(int32_t dt) {
  static const int32_t C[4][3] = {{77, 128, 112}, {143, 69, 33}, {168, 26, 33}, {255, 235, 194}}, NT[3] = {5, 5, 9}, Z0[3] = {0, 0, 0};
  int32_t q = nquiet, w[4], c = (mood + 1024) / 2, L[3], t[3];
  int st = q > 20000 ? 4 : q > 11000 ? 3 : q > 5000 ? 2 : 0, i, j, k, dark;
  if (se.on) co.cut -= dt;
  if (co.blink > 0 && !todo) co.blink -= dt;
  if (se.on && co.stage >= 2 && co.blink <= 0) { co.stage = 0; co.man = 0; corr_new(180); }  /* you play again: he is gone. The door stays open */
  else if (se.on && co.cut <= 0) {  /* one door further in. It never ends */
    co.cut = 15000; co.base++;
    for (i = j = 0; i < co.n; i++) if (co.id[i] >> 1 >= co.base) co.id[j++] = co.id[i];
    co.n = j;
    if (!j) open_one(0);
    corr_new(60);
  }
  if (!se.on && st == 3 && co.stage < 3) { co.stage = 3; if (!is_open((co.base + 1) * 2) && !is_open((co.base + 1) * 2 + 1)) open_one(1); co.man = 1; corr_new(250); }
  if (!se.on && st == 4 && co.stage == 3) { co.stage = 4; co.man = 2; corr_new(400); }
  if (!se.on && st == 2 && co.stage < 2) co.stage = 2;
  /* the lamps breathe with the band, and in the silence they die, from the far end towards you */
  w[0] = 1024 + (se.kick * 3 / 10 >> 6); w[1] = 1024 + (se.hit * 3 / 10 >> 6) + (se.kick / 10 >> 6); w[2] = 1000 + (se.hit / 2 >> 6); w[3] = 1024;
  if (!se.on) for (i = 0; i < 3; i++) { int32_t d = 2600 + (2 - i) * 1700; if (q > d) w[i] = q < d + 500 && hash((uint32_t)nclock / 55u + (uint32_t)i) > 32768u ? 819 : 36; }
  if (hash((uint32_t)nclock / 110u) > 64500u) w[1] = w[1] * 45 / 100;                          /* a bad wire */
  co.walk = (co.walk + dt) % 11000;                                                            /* somebody walks past the lamp in there */
  if (co.walk > 8000 && co.walk < 9300) w[3] = 1024 - m10(737, m10(ss10(8000, 8350, co.walk), ss10(9300, 8900, co.walk)));
  L[0] = mx10(169, 256, c); L[1] = mx10(220, 189, c); L[2] = mx10(210, 102, c);
  dark = co.blink > 0 || todo;
  for (i = 0; i < 4; i++) {
    static const int32_t D[3] = {256, 159, 67};
    int32_t b;
    co.z[i] += (w[i] - co.z[i]) * clampi(dt, 0, 45) / 45;
    b = dark ? 0 : ((co.z[i] + 24) & ~63) * 460 >> 10;                                          /* in steps, so that small changes cost nothing */
    for (j = 0; j < 4; j++) { for (k = 0; k < 3; k++) t[k] = C[j][k] * (i == 3 ? D[k] : L[k]) >> 8; nramp(i * 4 + j, t, dark ? Z0 : NT, b, j == K_PALE ? 128 : 15); }
  }
}

/* Is somebody there: a finger on a key, or something touched in the last eight seconds (loop() in main.c). A lit chord does not count */
static int hands_on(void) { return hands; }
static uint32_t presses;                 /* keys pressed so far, panel and MIDI (touch.h) */
#include "places.h"
#include "stage.h"
#include "bedroom.h"

#include "rabbits.h"
#include "cinema.h"
/* ---- what the rest of the firmware calls */
static void night_rows(int y0, int y1) { if (nscene) corr_rows(y0, y1); else road_rows(y0, y1); }
static void night_open(int s) {
  int i;
  if (!sq15[256]) {
    for (i = 0; i < 257; i++) sq15[i] = (uint16_t)(isq((uint32_t)i << 12) * 15u);
    for (i = 0; i < 130; i++) { int32_t q = 1048576 / (1024 + i * i * 4); bprof[i] = (uint16_t)(q * q >> 10); }
  }
  nscene = s; nquiet = 0; todo = 0x3FF; nver++;
  if(s<2 || s>=13){places_open();return;}
  if(s>=5){cine_open();return;}
  if(s==4){rabbits_open();return;}
  if (s == 3) bedroom_open();
  else if (s == 2) stage_open();

}
static void the_night(int32_t dt) {
  int i, want = CC.id ? (CC.third == 3 ? -1024 : CC.third == 4 ? 1024 : 0) : (int)mood;
  uint32_t h = 9u;
  nclock += dt;
  nquiet = se.on ? 0 : nquiet + dt;
  mood += (want - mood) * clampi(dt, 0, 200) / 600;
  if (absi(want - mood) < 24) mood = want;
  pic_q = nscene == 3 ? clampi(br_ms, 0, 30000) : -1;
  if(nscene<2 || nscene>=13) places_clock(dt); else if(nscene>=5) cine_clock(dt); else if(nscene==4) rabbits_clock(dt); else
  if (nscene == 3) bedroom_clock(dt); else stage_clock(dt);
  for (i = 0; i < 256; i++) MIX(h, npal[i]);
  npalsum = h;
  vw.kind = 3;
}
