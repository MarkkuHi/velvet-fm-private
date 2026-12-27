/* The pictures: unpacking, the man who walks, eight places and the views of the night. A picture is put together in strips of 24 rows,
 * one strip in each pass of loop(), so the keys are read about a hundred times a second while the screen is drawn.
 * Sending the whole screen takes 80 ms. So the camera stands still, every strip has a sum of all that shows in it, and a
 * strip whose sum is the same as last time is neither drawn nor sent. What moves can then move 20 to 30 times a second. */
#define STRIP 24
#define Q(x) ((int32_t)((x) * 65536 + 0.5))  /* only ever used on constants: worked out by the compiler */
static uint16_t sb[STRIP * 240];             /* the strip, RGB565 */
static int sy;                               /* its first row */
static uint8_t big[57600] POOL;              /* a view of the night (240 x 240), or a whole place and room to unpack beside it */
static uint8_t pa1[8800];                     /* the man who walks */
static uint8_t lightmap[128 * 80];
static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

/* ---- inflate (RFC 1951), straight into the place where it is needed */
typedef struct { const uint8_t *p; uint32_t b; int n; } bits_t;
typedef struct { uint16_t count[16], sym[288]; } huff_t;
static huff_t hl, hd;
static uint32_t getb(bits_t *s, int n) {
  uint32_t v;
  while (s->n < n) { s->b |= (uint32_t)*s->p++ << s->n; s->n += 8; }
  v = s->b & ((1u << n) - 1u);
  s->b >>= n;
  s->n -= n;
  return v;
}
static int hsym(bits_t *s, const huff_t *h) {
  int code = 0, first = 0, index = 0, len;
  for (len = 1; len < 16; len++) {
    int c = h->count[len];
    if (!s->n) { s->b = *s->p++; s->n = 8; }
    code |= (int)(s->b & 1u);
    s->b >>= 1;
    s->n--;
    if (code - c < first) return h->sym[index + (code - first)];
    index += c;
    first = (first + c) << 1;
    code <<= 1;
  }
  return -1;
}
static void hbuild(huff_t *h, const uint8_t *len, int n) {
  uint16_t of[16];
  int i;
  for (i = 0; i < 16; i++) h->count[i] = 0;
  for (i = 0; i < n; i++) h->count[len[i]]++;
  h->count[0] = 0;
  of[1] = 0;
  for (i = 1; i < 15; i++) of[i + 1] = (uint16_t)(of[i] + h->count[i]);
  for (i = 0; i < n; i++) if (len[i]) h->sym[of[len[i]]++] = (uint16_t)i;
}
static void inflate(const uint8_t *src, uint8_t *out, uint32_t max) {
  static const uint16_t LB[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
  static const uint8_t LX[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  static const uint16_t DB[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
  static const uint8_t ORD[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
  static uint8_t len[320];
  bits_t s = {src, 0, 0};
  uint32_t o = 0;
  int last, type, i;
  do {
    last = (int)getb(&s, 1);
    type = (int)getb(&s, 2);
    if (!type) {
      uint32_t n;
      s.b = 0; s.n = 0;
      n = s.p[0] | (uint32_t)s.p[1] << 8;
      s.p += 4;
      while (n-- && o < max) out[o++] = *s.p++;
      continue;
    }
    if (type == 1) {
      for (i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      hbuild(&hl, len, 288);
      for (i = 0; i < 30; i++) len[i] = 5;
      hbuild(&hd, len, 30);
    } else {
      int nl = (int)getb(&s, 5) + 257, nd = (int)getb(&s, 5) + 1, nc = (int)getb(&s, 4) + 4;
      for (i = 0; i < 19; i++) len[i] = 0;
      for (i = 0; i < nc; i++) len[ORD[i]] = (uint8_t)getb(&s, 3);
      hbuild(&hl, len, 19);
      for (i = 0; i < nl + nd;) {
        int c = hsym(&s, &hl), r, v = 0;
        if (c < 0) return;
        if (c < 16) { len[i++] = (uint8_t)c; continue; }
        if (c == 16) { v = i ? len[i - 1] : 0; r = 3 + (int)getb(&s, 2); }
        else r = c == 17 ? 3 + (int)getb(&s, 3) : 11 + (int)getb(&s, 7);
        while (r-- && i < nl + nd) len[i++] = (uint8_t)v;
      }
      hbuild(&hd, len + nl, nd);
      hbuild(&hl, len, nl);
    }
    for (;;) {
      int c = hsym(&s, &hl);
      uint32_t n, d;
      if (c < 0 || c == 256) break;
      if (c < 256) { if (o < max) out[o++] = (uint8_t)c; continue; }
      c -= 257;
      if (c > 28) return;
      n = LB[c] + getb(&s, LX[c]);
      c = hsym(&s, &hd);
      if (c < 0 || c > 29) return;
      d = DB[c] + getb(&s, c < 4 ? 0 : (c >> 1) - 1);
      if (d > o) return;
      while (n-- && o < max) { out[o] = out[o - d]; o++; }
    }
  } while (!last);
}

/* ---- sets: one picture at a time stays unpacked, and the next is the difference between them */
typedef struct { int16_t set, fr; uint8_t *buf; } show_t;
static show_t base = {-1, -1, big}, p1 = {-1, -1, pa1};
static int room_dirty = 1;       /* something else has been unpacked in the free half */
static uint8_t *room(void) { return big + 40960; }  /* a place leaves 16 KB beside it */
static void apply(show_t *s, int f, int whole) {
  const set_t *t = &SETS[s->set];
  uint32_t n = (uint32_t)(t->w * t->h), i;
  const uint8_t *z = ART + FRAME_AT[t->first + f];
  if (whole) { inflate(z, s->buf, n); return; }
  {
    uint8_t *r = room();
    room_dirty = 1;
    inflate(z, r, n);
    for (i = 0; i < n; i++) s->buf[i] ^= r[i];
  }
}
static int up(int set, int f) { return FRAME_UP[SETS[set].first + f]; }
static void show(show_t *s, int set, int f) {
  uint8_t down[48];
  int n = 0, a = f, b, i;
  if (s->set == set && s->fr == f) return;
  if (s->set != set) { s->set = (int16_t)set; s->fr = -1; }
  /* from the new one towards its root, until the one that is already here, or a parent they share */
  for (;;) {
    b = s->fr;
    while (b >= 0 && b != a) b = up(set, b);
    if (b == a) break;
    down[n++] = (uint8_t)a;
    if (up(set, a) < 0) { b = -1; break; }
    a = up(set, a);
  }
  if (b >= 0) while (s->fr != b) { apply(s, s->fr, 0); s->fr = (int16_t)up(set, s->fr); }  /* back the way it came */
  for (i = n - 1; i >= 0; i--) apply(s, down[i], up(set, down[i]) < 0);
  s->fr = (int16_t)f;
}

/* ---- colours */
static inline uint16_t rgb(int32_t r, int32_t g, int32_t b) {
  r = r > 255 ? 255 : r < 0 ? 0 : r; g = g > 255 ? 255 : g < 0 ? 0 : g; b = b > 255 ? 255 : b < 0 ? 0 : b;
  return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}
static inline uint16_t mixc(uint16_t a, int32_t r, int32_t g, int32_t b, int32_t k) {  /* towards r g b, k 0..32 */
  int32_t R = a >> 11, G_ = a >> 5 & 63, B = a & 31;
  R += (((r >> 3) - R) * k) >> 5; G_ += (((g >> 2) - G_) * k) >> 5; B += (((b >> 3) - B) * k) >> 5;
  return (uint16_t)(R << 11 | G_ << 5 | B);
}
static inline uint16_t addc(uint16_t a, int32_t r, int32_t g, int32_t b, int32_t q) {  /* lamp light on top, q 0..256 */
  int32_t R = a >> 11, G_ = a >> 5 & 63, B = a & 31;
  R += (R * q * 3 >> 10) + (r * q >> 12); G_ += (G_ * q * 3 >> 10) + (g * q >> 11); B += (B * q * 3 >> 10) + (b * q >> 12);
  return (uint16_t)((R > 31 ? 31 : R) << 11 | (G_ > 63 ? 63 : G_) << 5 | (B > 31 ? 31 : B));
}

/* ---- small things on top, listed once a picture and drawn in every strip they touch. In screen pixels */
enum { O_HALO = 1, O_DOT, O_LINE, O_LIT, O_SKYDOT, O_SKYHALO, O_MOON, O_SHADOW };
typedef struct { int16_t x, y, a, b; uint8_t kind, r, g, bl; } op_t;
static op_t ops[190];
static int nops;
static void op(int kind, int32_t x, int32_t y, int32_t a, int32_t b, uint32_t c) {
  op_t *o;
  if (nops >= 190) return;
  o = &ops[nops++];
  o->x = (int16_t)clampi(x, -2000, 2000); o->y = (int16_t)clampi(y, -2000, 2000); o->a = (int16_t)a; o->b = (int16_t)b;
  o->kind = (uint8_t)kind; o->r = (uint8_t)(c >> 16); o->g = (uint8_t)(c >> 8); o->bl = (uint8_t)c;
}
static uint32_t dim(uint32_t c, int32_t g) {  /* a colour in lamp light, Q8 */
  int32_t r = (int32_t)(c >> 16 & 255u) * g >> 8, gg = (int32_t)(c >> 8 & 255u) * g >> 8, b = (int32_t)(c & 255u) * g >> 8;
  return (uint32_t)clampi(r, 0, 255) << 16 | (uint32_t)clampi(gg, 0, 255) << 8 | (uint32_t)clampi(b, 0, 255);
}

/* ---- what the picture is made of right now */
typedef struct {
  uint8_t kind;                 /* 0 dark, 2 a place, 3 a view of the night */
  int32_t cam;                  /* places: first column, Q16 */
  int walker; int32_t wx, wy; uint8_t wflip, wet, rain; int32_t mist; uint32_t mistc;
} view_t;
static view_t vw;
static uint32_t sig[10], drawn[10];
static uint8_t hot[10];                    /* somebody or something moves here: these strips go first */
static uint16_t use_n[10], use_l[10];      /* places: which signs and which lamps show in each strip */
static uint8_t use_w[10], use_a[10];       /* which windows, and water */
static uint32_t sum_w[8], sum_n[16], sum_l[16], sum_a, sum_bg, bg_seen[10], rain_t[10], wet_t, picn;
#define MIX(h, v) ((h) = ((h) ^ (uint32_t)(v)) * 16777619u)
typedef struct { uint8_t on, kind, paint, empty, dark; int8_t d; int32_t x, y, v, dist; } mover_t;  /* x Q16 in the map */
static mover_t mo[3];
static int32_t mday;                       /* light on what moves, Q8 */
static uint8_t lut3[256][3];
static uint16_t lampc[16][3];
static uint16_t wlut[16];
static uint8_t lampn;

static int32_t mirror(int32_t vy, int y) {  /* a wet street gives back what stands above it, in broken rows. -1: not here */
  if (!vw.wet || vy < vw.wet || !((y * 7 + y / 3) & 3)) return -1;
  vy = vw.wet - 1 - (vy - vw.wet) * 9 / 4;
  return vy > 0 ? vy : -1;
}
static void row_place(uint16_t *d, int y) {
  int32_t vy = (y * 2) / 3, x, u0 = vw.cam, row = (y & 3) * 4;
  const uint8_t *s = big + vy * 256, *m = lightmap + (vy >> 1) * 128;
  int32_t mir = mirror(vy, y);
  if (mir >= 0) { s = big + mir * 256; m = lightmap + (mir >> 1) * 128; u0 += (sinq((uint32_t)y * 600000000u + wet_t * 700000000u) * 4) & ~65535; if (u0 < 0) u0 = 0; }
  for (x = 0; x < 240; x++) {
    int32_t u = (u0 + x * 43691) >> 16, i, r, g, b, k, e;
    if (u > 255) u = 255;
    i = s[u];
    r = lut3[i][0]; g = lut3[i][1]; b = lut3[i][2];
    e = BAYER[row + (x & 3)];
    k = m[u >> 1];
    if (k && (i < 64 || i > 111)) {
      const uint16_t *c = lampc[k >> 4];
      k = (k & 15) * 16 + e - 8;
      if (k > 0) { r += ((r + 40) * c[0] >> 8) * k >> 8; g += ((g + 40) * c[1] >> 8) * k >> 8; b += ((b + 40) * c[2] >> 8) * k >> 8; }
    }
    e >>= 1;
    d[x] = rgb(r + e, g + (e >> 1), b + e);
  }
}
/* everything that moves is set down on whole screen pixels, so it never flickers between two widths */
#define PX(x) (((x) - vw.cam) / 43691)     /* map, Q16 -> screen */
static void draw_walker(void) {
  const set_t *t = &SETS[S_WALK0 + vw.walker];
  int32_t left = PX(vw.wx) + (vw.wflip ? -(t->x + t->w) : t->x) * 3 / 2, top = (vw.wy + t->y) * 3 / 2, x, y, w = t->w * 3 / 2, h = t->h * 3 / 2;
  for (y = 0; y < STRIP; y++) {
    int32_t r = y + sy - top, up_ = 0;
    uint16_t *d = sb + y * 240;
    if (vw.wet && r >= h) { r = 2 * h - 1 - r; up_ = 1; if ((y + sy) % 3 == 0) continue; }
    if (r < 0 || r >= h) continue;
    r = r * 2 / 3 * t->w;
    for (x = left < 0 ? 0 : left; x < left + w && x < 240; x++) {
      int32_t u = (x - left) * 2 / 3;
      uint8_t c = pa1[r + (vw.wflip ? t->w - 1 - u : u)];
      if (c) d[x] = up_ ? (uint16_t)((d[x] >> 1 & 0x7BEFu) + (wlut[c] >> 1 & 0x7BEFu)) : wlut[c];
    }
  }
}
enum { M_SEDAN, M_WAGON, M_CAT, M_WEED, M_KINDS };
static const char *const MOVER[M_KINDS + 2][10] = {
  {"         ######           ", "       ##WWW#WWW##        ", "      ##WWWW#WWWW##       ", " #####################    ", " #######################  ", "R########################L", "R########################L", " ##kkkk##########kkkk#### ", "   kookk         kookk    ", "    kk            kk      "},
  {"      ##############      ", "     #WWW#WWWW#WWWW#      ", "    ##WWW#WWWW#WWWW##     ", " #=====================#  ", " #=====================## ", "R########################L", "R########################L", " ##kkkk##########kkkk#### ", "   kookk         kookk    ", "    kk            kk      "},
  {"c        c  ", "c       ccc ", " c      cEc ", " ccccccccc  ", "  cccccccc  ", "  c c  c c  ", " c  c  c  c "},
  {"  w w w  ", " w ww ww ", "w ww w w ", "ww w ww w", "w w ww ww", " ww w ww ", "  ww ww  "},
  {" c      c   ", "c       ccc ", "c       cEc ", " ccccccccc  ", "  cccccccc  ", "   cc cc    ", "   c  c c   "},
  {" ww w ww ", "w ww w w ", "ww w ww w", " w ww ww ", "ww w w ww", "w w ww w ", " w ww w  "}};
static const uint8_t MOVERW[M_KINDS] = {26, 26, 12, 9}, MOVERH[M_KINDS] = {10, 10, 7, 7};
static const uint8_t PAINT[7][3] = {{138, 28, 34}, {216, 210, 192}, {39, 70, 106}, {47, 90, 74}, {34, 34, 42}, {185, 138, 58}, {109, 127, 134}};
static void draw_mover(const mover_t *m) {
  int32_t w = MOVERW[m->kind] * 3 / 2, h = MOVERH[m->kind] * 3 / 2, left = PX(m->x) - w / 2, top = m->y * 3 / 2 - h, x, y;
  int still = m->v == 0, step_ = m->kind >= M_CAT && !still && (m->dist >> 18 & 1);
  const char *const *S = MOVER[step_ ? M_KINDS + m->kind - M_CAT : m->kind];
  const uint8_t *p = PAINT[m->paint];
  for (y = 0; y < STRIP; y++) {
    int32_t r = y + sy - top, up_ = 0;
    uint16_t *d = sb + y * 240;
    if (vw.wet && r >= h) { r = 2 * h - 1 - r; up_ = 1; if ((y + sy) % 3 == 0) continue; }
    if (r < 0 || r >= h) continue;
    r = r * 2 / 3;
    for (x = left < 0 ? 0 : left; x < left + w && x < 240; x++) {
      int32_t u = (x - left) * 2 / 3, k = mday;
      char q;
      uint16_t c;
      if (m->d < 0) u = MOVERW[m->kind] - 1 - u;
      q = S[r][u];
      switch (q) {
        case ' ': continue;
        case '#': if (r > 5) k = k * 5 / 9; else if (r == 3) k = k * 5 / 4; c = rgb(p[0] * k >> 8, p[1] * k >> 8, p[2] * k >> 8); break;
        case '=': c = rgb(122 * k >> 8, 84 * k >> 8, 50 * k >> 8); break;
        case 'W': c = !m->empty && ((u == 14 && r == 1) || ((u == 14 || u == 15 || u == 13) && r == 2)) ? rgb(8, 8, 10) : rgb(30 + (k >> 2), 38 + (k >> 2), 52 + (k >> 2)); break;
        case 'k': c = rgb(12, 11, 14); break;
        case 'o': c = (m->dist >> 17 & 1) ^ (u & 1) ? rgb(150 * k >> 8, 150 * k >> 8, 156 * k >> 8) : rgb(60 * k >> 8, 60 * k >> 8, 64 * k >> 8); break;
        case 'L': c = m->dark ? rgb(60, 58, 50) : rgb(255, 246, 214); break;
        case 'R': c = m->dark ? rgb(60, 12, 10) : still ? rgb(255, 70, 48) : rgb(196, 24, 16); break;
        case 'E': c = still ? rgb(214, 236, 120) : rgb(8, 8, 12); break;
        case 'w': c = (r + u) & 1 ? rgb(150 * k >> 8, 116 * k >> 8, 74 * k >> 8) : rgb(96 * k >> 8, 72 * k >> 8, 46 * k >> 8); break;
        default: c = rgb(10, 9, 14);
      }
      d[x] = up_ ? (uint16_t)((d[x] >> 1 & 0x7BEFu) + (c >> 1 & 0x7BEFu)) : c;
    }
  }
}
static uint32_t hash(uint32_t i) { i = (i + 17u) * 2654435761u; i ^= i >> 15; i *= 2246822519u; i ^= i >> 13; return i >> 16; }  /* 0..65535 */
static void draw_rain(void) {
  int i, s = sy / STRIP, y;
  uint32_t t = rain_t[s];
  for (i = 0; i < 54; i++) {
    uint32_t h = hash((uint32_t)i), sp = 330u + (h & 127u);
    int32_t Y = (int32_t)((h * 260u >> 16) + t * sp / 1000u) % 260 - 10, x = (int32_t)(hash((uint32_t)i + 90u + t * sp / 260000u) * 250u >> 16);
    for (y = Y < sy ? sy : Y; y < Y + 9 && y < sy + STRIP; y++) { int32_t X = x - (y - Y) / 5; if ((unsigned)X < 240u) { uint16_t *d = &sb[(y - sy) * 240 + X]; *d = mixc(*d, 150, 162, 186, vw.rain * (i & 3 ? 10 : 18) >> 3); } }
  }
}
static void draw_mist(void) {  /* two slow banks that slide over each other. mist: the time, mistc: colour and the middle row */
  int32_t mid = (int32_t)(vw.mistc >> 24) * 3 / 2, x, y;
  for (y = sy; y < sy + STRIP; y++) {
    int32_t e = 256 - (y - mid) * (y - mid) * 256 / 1500;
    if (e <= 0) continue;
    for (x = 0; x < 240; x++) {
      uint32_t a = (uint32_t)(x + 4000 + (vw.mist >> 1)), b = (uint32_t)(x * 2 + 9000 - vw.mist);
      int32_t fa = a & 63u, fb = b & 63u, na = (int32_t)(hash(a >> 6) >> 8) * (64 - fa) + (int32_t)(hash((a >> 6) + 1u) >> 8) * fa, nb = (int32_t)(hash((b >> 6) + 99u) >> 8) * (64 - fb) + (int32_t)(hash((b >> 6) + 100u) >> 8) * fb;
      int32_t k = ((na + nb) >> 7) * e >> 8;  /* 0..255 */
      k = (k * 21 + BAYER[(y & 3) * 4 + (x & 3)] * 16) >> 8;
      if (k > 3) { uint16_t *d = &sb[(y - sy) * 240 + x]; *d = mixc(*d, vw.mistc >> 16 & 255, vw.mistc >> 8 & 255, vw.mistc & 255, k - 3); }
    }
  }
}
static int sky_at(int x, int y) { int32_t u = (vw.cam + x * 43691) >> 16; int c = vw.kind == 2 ? big[((y * 2) / 3) * 256 + (u > 255 ? 255 : u)] : 0; return c > 63 && c < 80; }
enum { L_BACK, L_FRONT };  /* behind what moves, or in front of it */

static int opsplit;  /* the first of those in front */
static void draw_ops(int from, int to) {
  int i, x, y;
  for (i = from; i < to; i++) {
    const op_t *o = &ops[i];
    if (o->kind == O_HALO || o->kind == O_SKYHALO || o->kind == O_MOON || o->kind == O_SHADOW) {
      int r = o->a, ry = o->kind == O_SHADOW ? r / 6 : r, y0 = o->y - ry, y1 = o->y + ry;
      int32_t k = 65536 / (r * r + 1);
      if (y0 < sy) y0 = sy;
      if (y1 >= sy + STRIP) y1 = sy + STRIP - 1;
      for (y = y0; y <= y1; y++) {
        uint16_t *d = sb + (y - sy) * 240;
        int dy = o->kind == O_SHADOW ? (y - o->y) * 6 : y - o->y, x0 = clampi(o->x - r, 0, 240), x1 = clampi(o->x + r + 1, 0, 240);
        for (x = x0; x < x1; x++) {
          int32_t dx = x - o->x, q = 256 - ((dx * dx + dy * dy) * k >> 8);
          if (q <= 0) continue;
          if (o->kind == O_SHADOW) { d[x] = mixc(d[x], 4, 4, 10, q * o->b >> 11); continue; }
          if (o->kind != O_HALO && !sky_at(x, y)) continue;
          if (o->kind == O_MOON) { d[x] = rgb(o->r, o->g, o->bl); continue; }
          q = (q * q >> 8) * o->b >> 8;
          q = (q + BAYER[(y & 3) * 4 + (x & 3)] - 6) & ~15;
          if (q > 0) d[x] = addc(d[x], o->r, o->g, o->bl, q);
        }
      }
    } else if (o->kind == O_LINE) {  /* down and across: a wide, b long. Slants one pixel in eight when it is rain */
      for (y = o->y < sy ? sy : o->y; y < o->y + o->b && y < sy + STRIP; y++)
        for (x = 0; x < o->a; x++) if ((unsigned)(o->x + x) < 240u) sb[(y - sy) * 240 + o->x + x] = rgb(o->r, o->g, o->bl);
    } else {  /* dots, a x a pixels */
      for (y = o->y < sy ? sy : o->y; y < o->y + o->a && y < sy + STRIP; y++)
        for (x = o->x < 0 ? 0 : o->x; x < o->x + o->a && x < 240; x++) {
          uint16_t *d = sb + (y - sy) * 240 + x;
          if (o->kind == O_SKYDOT && !sky_at(x, y)) continue;
          *d = o->kind == O_LIT ? addc(*d, o->r, o->g, o->bl, o->b) : o->b >= 32 ? rgb(o->r, o->g, o->bl) : mixc(*d, o->r, o->g, o->bl, o->b);
        }
    }
  }
}
static uint32_t todo, npalsum, nver;         /* night.h: strips to work out, the sum of the light, how many times something has changed */
static uint16_t npal[256];
static int nscene;
static void night_rows(int y0, int y1);
static void cine_over(void);
static uint32_t cine_sum(int strip);
static void rabbits_over(void);
static uint32_t rabbits_sum(int strip);
static void bedroom_over(void);
static uint32_t bedroom_sum(int strip);
static void places_over(void);
static uint32_t places_sum(int i);
static void stage_over(void);
static uint32_t stage_sum(int strip);
static void draw_picture(void) {
  int y;
  if (vw.kind == 3 && (todo >> (sy / STRIP) & 1u)) { night_rows(sy, sy + STRIP); todo &= ~(1u << (sy / STRIP)); }
  for (y = 0; y < STRIP; y++) {
    uint16_t *d = sb + y * 240;
    int x;
    if (vw.kind == 3) { const uint8_t *m = big + (y + sy) * 240; for (x = 0; x < 240; x++) d[x] = npal[m[x]]; }
    else if (vw.kind == 2) row_place(d, y + sy);
    else for (x = 0; x < 240; x++) d[x] = 0;
  }
  if (vw.kind == 3 && nscene == 2) stage_over();
  if (vw.kind == 3 && nscene == 3) bedroom_over();
  if (vw.kind==3 && (nscene<2 || nscene>=13)) places_over();
  else if (vw.kind==3 && nscene>=5) cine_over();
  if (vw.kind==3 && nscene==4) rabbits_over();
  if (vw.mist && vw.mistc) draw_mist();
  draw_ops(0, opsplit);
  if (vw.kind == 2) { int i; if (vw.walker >= 0) draw_walker(); for (i = 0; i < 3; i++) if (mo[i].on) draw_mover(&mo[i]); }
  draw_ops(opsplit, nops);
  if (vw.rain) draw_rain();
}

/* ---- the sum of all that shows in each strip */
static int touches(int i, int32_t y0, int32_t y1) { return y1 >= i * STRIP && y0 < (i + 1) * STRIP; }
static void add_up(void) {
  int i, j;
  for (i = 0; i < 10; i++) {
    uint32_t h = 2166136261u;
    int y0 = i * STRIP;
    hot[i] = 0;
    MIX(h, vw.kind);
    if (vw.kind == 3) {
      MIX(h, npalsum); MIX(h, nscene); MIX(h, todo >> i & 1u ? nver : 0);
      if(nscene<2 || nscene>=13) MIX(h,places_sum(i));
      else if(nscene>=5) MIX(h,cine_sum(i));
      if(nscene==4)MIX(h,rabbits_sum(i));
      if (nscene == 2) MIX(h, stage_sum(i));
      if (nscene == 3) MIX(h, bedroom_sum(i));
    } else if (vw.kind == 2) {
      MIX(h, vw.cam); MIX(h, bg_seen[i]); MIX(h, vw.wet);
      for (j = 0; j < 16; j++) { if (use_n[i] >> j & 1) MIX(h, sum_n[j]); if (use_l[i] >> j & 1) MIX(h, sum_l[j]); if (j < 8 && (use_w[i] >> j & 1)) MIX(h, sum_w[j]); }
      if (use_a[i]) MIX(h, sum_a);
      if (vw.wet && y0 + STRIP > vw.wet * 3 / 2) MIX(h, wet_t);
      if (vw.rain) { MIX(h, rain_t[i]); MIX(h, vw.rain); }
      if (vw.mist && vw.mistc && touches(i, (int32_t)(vw.mistc >> 24) * 3 / 2 - 39, (int32_t)(vw.mistc >> 24) * 3 / 2 + 39)) { MIX(h, vw.mist); MIX(h, vw.mistc); }
      if (vw.walker >= 0) {
        const set_t *t = &SETS[S_WALK0 + vw.walker];
        int32_t a = (vw.wy + t->y) * 3 / 2, b = a + t->h * 3 / 2;
        if (touches(i, a, vw.wet ? 239 : b)) { hot[i] = 1; MIX(h, PX(vw.wx)); MIX(h, p1.fr); MIX(h, wlut[5]); }
      }
      for (j = 0; j < 3; j++) if (mo[j].on && touches(i, mo[j].y * 3 / 2 - 16, vw.wet ? mo[j].y * 3 / 2 + 16 : mo[j].y * 3 / 2)) { hot[i] = mo[j].v != 0; MIX(h, PX(mo[j].x)); MIX(h, mo[j].dark * 2 + (mo[j].v == 0)); MIX(h, mo[j].dist >> 17); MIX(h, mday); }
    }
    for (j = 0; j < nops; j++) {
      const op_t *o = &ops[j];
      int32_t r = o->kind == O_LINE ? 0 : o->kind == O_SHADOW ? o->a / 6 : o->a, e = o->kind == O_LINE ? o->b : r;
      if (touches(i, o->y - r, o->y + e)) { MIX(h, o->x * 1024 + o->y); MIX(h, o->a * 65536 + o->b); MIX(h, (uint32_t)o->kind << 24 | (uint32_t)o->r << 16 | (uint32_t)o->g << 8 | o->bl); }
    }
    sig[i] = h;
  }
}
