/* The sound of Velvet FM in whole numbers: six operators in DX7 format, soft drums, chorus, echo, reverb, dust and tape.
 * Envelopes and tables follow Google's open msfa engine (Apache 2.0), as the web version does.
 * Everything here runs inside audio(). 64 frames at a time. Levels are Q15 (32768 = 1.0) unless a comment says otherwise. */
#define N 64
#define MAXV 13
#define ONE 32768
#define ENV_TOP 285212672

static uint32_t rs1 = 0x2F6E2B1u;
static uint32_t rnd(void) { rs1 ^= rs1 << 13; rs1 ^= rs1 >> 17; rs1 ^= rs1 << 5; return rs1; }
static int32_t rndi(int32_t n) { return (int32_t)((rnd() >> 16) * (uint32_t)n >> 16); }  /* 0..n-1, n < 65536 */
static int32_t clampi(int32_t v, int32_t a, int32_t b) { return v < a ? a : v > b ? b : v; }
static int32_t mulq(int32_t a, int32_t b, int s) { return (int32_t)(((int64_t)a * b) >> s); }

static inline int32_t sinq(uint32_t ph) {  /* 2^32 is a whole turn */
  uint32_t i = ph >> 22;
  int32_t a = SINE_T[i];
  return a + (((SINE_T[i + 1] - a) * (int32_t)((ph >> 14) & 255u)) >> 8);
}
static uint32_t exp2m(uint32_t fr) {  /* 2^(fr / 2^24), Q30, fr < 2^24 */
  uint32_t i = fr >> 16, f = fr >> 8 & 255u;
  return EXP_T[i] + (((EXP_T[i + 1] - EXP_T[i]) >> 8) * f);
}
static int32_t gain_of(int32_t lev) {  /* 2^(lev / 2^24 - 14), Q22 */
  int32_t ip = (lev >> 24) - 14, sh = 8 - ip;
  return sh > 30 ? 0 : (int32_t)(exp2m((uint32_t)lev & 0xFFFFFFu) >> (sh < 1 ? 1 : sh));
}
static int32_t tanhq(int32_t x) {  /* Q15 in, 1.0 out at most */
  int32_t a = x < 0 ? -x : x, y;
  if (a > 131071) a = 131071;
  y = TANH_T[a >> 8] + (((TANH_T[(a >> 8) + 1] - TANH_T[a >> 8]) * (a & 255)) >> 8);
  return x < 0 ? -y : y;
}

/* ---- envelopes */
typedef struct { int32_t lev, t, inc; uint8_t i, up, down, rs; const uint8_t *p; int32_t ol; } env_t;
static int32_t outl(int32_t x) { return x >= 20 ? 28 + x : LUTL[x]; }
static void env_go(env_t *e, int i) {
  int32_t q;
  e->i = (uint8_t)i;
  if (i > 3) return;
  q = ((outl(e->p[4 + i]) >> 1) << 6) + e->ol - 4256;
  e->t = (q < 16 ? 16 : q) * 65536;
  e->up = e->t > e->lev;
  q = ((e->p[i] * 41) >> 6) + e->rs;
  if (q > 63) q = 63;
  e->inc = (4 + (q & 3)) << (8 + (q >> 2));
}
static int32_t env_next(env_t *e) {
  if (e->i < 3 || (e->i < 4 && !e->down)) {
    if (e->up) {
      if (e->lev < 112459776) e->lev = 112459776;
      e->lev += ((ENV_TOP - e->lev) >> 24) * e->inc;
      if (e->lev >= e->t) { e->lev = e->t; env_go(e, e->i + 1); }
    } else {
      e->lev -= e->inc;
      if (e->lev <= e->t) { e->lev = e->t; env_go(e, e->i + 1); }
    }
  }
  return e->lev;
}
static void pe_go(env_t *e, int i) {
  e->i = (uint8_t)i;
  if (i > 3) return;
  e->t = PLEV[e->p[4 + i]] * 524288;
  e->up = e->t > e->lev;
  e->inc = PRATE[e->p[i]] * 1143;
}
static int32_t pe_next(env_t *e) {
  if (e->i < 3 || (e->i < 4 && !e->down)) {
    e->lev += e->up ? e->inc : -e->inc;
    if (e->up ? e->lev >= e->t : e->lev <= e->t) { e->lev = e->t; pe_go(e, e->i + 1); }
  }
  return e->lev;
}

/* ---- a voice. p points at a patch that stays put: a bank patch or a slot the player's sound was copied to */
typedef struct {
  uint8_t on, key, down, band, trk, wave, rand;
  uint32_t age;
  int32_t left;           /* blocks until the band lets go, -1 never */
  int32_t g, w;           /* band: level and reverb send, Q12 */
  uint8_t pat[156];
  env_t env[6], pe;
  uint32_t base[6], ph[6];
  int32_t gn[6], ams[6];
  uint8_t fix;
  int32_t f0, f1;
  uint32_t lph, ld, lst, li1, li2;
  uint8_t ldone;
  int32_t pmd, amd;       /* Q16 */
  uint8_t lit;            /* 0.5: a chord that lies there. mc, mm: louder and brighter, Q12, 4096 as the patch says */
  int32_t mc, mm, sw;
} voice_t;
static voice_t vo[MAXV];
static uint32_t vage;
static volatile int32_t vmax = 12, au_load;
static int32_t bus[2][N], vbuf[N], lead[N], band[N], sendb[N];

static int32_t curve(int32_t g, int32_t d, int32_t c) {
  int32_t s = c == 0 || c == 3 ? (g * d * 329) >> 12 : (EXPS[g > 32 ? 32 : g] * d * 329) >> 15;
  return c < 2 ? -s : s;
}
static void v_off(voice_t *v) {
  int o;
  if (!v->down) return;
  v->down = 0;
  for (o = 0; o < 6; o++) { v->env[o].down = 0; env_go(&v->env[o], 3); }
  v->pe.down = 0;
  pe_go(&v->pe, 3);
}
static int v_worth(const voice_t *v) { return v->down ? v->band ? 1 : v->lit ? 3 : 2 : 0; }  /* let go, drifting, under a finger, lit */
static voice_t *v_new(void) {  /* a free one, else the oldest of those worth least */
  voice_t *b = 0;
  int i, n = 0;
  for (i = 0; i < MAXV; i++) n += vo[i].on;
  if (n < vmax)
    for (i = 0; i < MAXV; i++)
      if (!vo[i].on) return &vo[i];
  for (i = 0; i < MAXV; i++)
    if (vo[i].on && (!b || v_worth(&vo[i]) < v_worth(b) || (v_worth(&vo[i]) == v_worth(b) && vo[i].age < b->age))) b = &vo[i];
  return b;
}
static int v_render(voice_t *v, int32_t *out);
static int32_t cutoff[N];   /* the last block of a note that had to make room, on its way to nothing: no click */
static voice_t *v_start(const uint8_t *p, int key, int vel) {
  voice_t *v = v_new();
  int32_t n = clampi(key + p[144] - 24, 0, 127), o, r, a;
  uint32_t ninc = note_inc(n);
  if (v->on) {
    static int32_t t[N];
    for (o = 0; o < N; o++) t[o] = 0;
    v_render(v, t);
    for (o = 0; o < N; o++) cutoff[o] += mulq(t[o], v->band ? v->g : 4096, 12) / N * (N - 1 - o);
  }
  for (o = 0; o < 156; o++) v->pat[o] = p[o];
  p = v->pat;
  v->on = v->down = 1;
  v->key = (uint8_t)key;
  v->band = v->lit = 0;
  v->mc = v->mm = 4096;
  v->sw = 0;
  v->left = -1;
  v->age = ++vage;
  v->fix = 0;
  v->f0 = v->f1 = 0;
  for (o = 0; o < 6; o++) {
    const uint8_t *q = p + o * 21;
    env_t *e = &v->env[o];
    int32_t ol = outl(q[16]), off = n - q[8] - 17;
    ol += off >= 0 ? curve(off / 3, q[10], q[12]) : curve(-off / 3, q[9], q[11]);
    ol = (ol > 127 ? 127 : ol) * 32;
    ol += ((q[15] * (VEL_T[vel >> 1] - 239) + 7) >> 3) * 16;
    e->ol = ol < 0 ? 0 : ol;
    e->rs = (uint8_t)((q[13] * clampi(n / 3 - 7, 0, 31)) >> 3);
    e->p = q;
    e->lev = 0;
    e->down = 1;
    env_go(e, 0);
    v->ams[o] = AMS_T[q[14] & 3];
    v->ph[o] = 0;
    v->gn[o] = 0;
    if (q[17]) {  /* a fixed pitch, in log2 Q20 */
      uint32_t l = (uint32_t)(((q[18] & 3) * 100 + q[19]) * 34833 + 17376509), ip = l >> 20;
      if (q[20] > 7) l += (uint32_t)(841 * (q[20] - 7)), ip = l >> 20;
      v->fix |= (uint8_t)(1u << o);
      v->base[o] = exp2m((l & 0xFFFFFu) << 4) >> (30u - ip);
    } else {
      uint64_t b = (uint64_t)ninc * (q[18] ? q[18] * 2u : 1u);
      uint32_t f = (65536u * (100u + q[19]) + 50u) / 100u, d = (uint32_t)(1048576 + 546 * (q[20] - 7));
      b = ((uint64_t)(uint32_t)(b >> 1) * f) >> 16;
      v->base[o] = (uint32_t)(((uint64_t)(uint32_t)b * d) >> 20);
    }
  }
  v->pe.p = p + 126;
  v->pe.lev = PLEV[p[133]] * 524288;
  v->pe.down = 1;
  pe_go(&v->pe, 0);
  r = p[137] ? (165 * p[137]) >> 6 : 1;
  r *= r < 160 ? 11 : 11 + ((r - 160) >> 4);
  v->ld = (uint32_t)r * 36558u;
  v->wave = p[142];
  v->lph = p[141] ? 0x80000000u : rnd();
  v->rand = (uint8_t)rnd();
  a = 99 - p[138];
  v->lst = 0;
  v->ldone = a == 99;
  if (a != 99) {
    a = (16 + (a & 15)) << (1 + (a >> 4));
    v->li1 = 36558u * (uint32_t)a;
    a &= 0xFF80;
    v->li2 = 36558u * (uint32_t)(a < 128 ? 128 : a);
  }
  v->pmd = (((p[139] * 165) >> 6) * PMS_T[p[143] & 7]);  /* Q16 */
  v->amd = ((p[140] * 165) >> 6) * 256;
  return v;
}

static int v_render(voice_t *v, int32_t *out) {  /* adds 64 frames to out, 0 once it is silent */
  const uint8_t *alg = &ALG_T[v->pat[134] * 6];
  uint8_t has[3] = {1, 0, 0}, live = 0;
  uint32_t o, old = v->lph, pi, pf;
  int32_t lv, dl, x, i, fbv = v->pat[135];
  v->lph += v->ld;
  if (v->lph < old) v->rand = (uint8_t)(v->rand * 179 + 17);
  x = (int32_t)(v->lph >> 16);
  switch (v->wave) {
    case 0: lv = x < 32768 ? x * 2 : 131071 - x * 2; break;
    case 1: lv = (98304 - x) & 65535; break;
    case 2: lv = (x + 32768) & 65535; break;
    case 3: lv = x < 32768 ? 65535 : 0; break;
    case 4: lv = 32768 + sinq(v->lph); break;
    default: lv = ((v->rand ^ 128) + 1) * 256;
  }
  if (!v->ldone) {
    old = v->lst;
    v->lst += v->lst < 0x80000000u ? v->li1 : v->li2;
    if (v->lst < old) v->ldone = 1;
  }
  dl = v->ldone ? 65536 : v->lst < 0x80000000u ? 0 : (int32_t)((v->lst - 0x80000000u) >> 15);
  /* pitch, log2 Q24: the envelope and (lfo - 1/2) * depth * 2 */
  x = pe_next(&v->pe) + mulq(mulq(lv - 32768, dl, 16), v->pmd, 7);
  pi = (uint32_t)((x >> 24) + 8);
  pf = exp2m((uint32_t)x & 0xFFFFFFu) >> 6;  /* Q24 */
  for (o = 0; o < 6; o++) {
    int32_t fl = alg[o], e = env_next(&v->env[o]), g0, g1, g, dg, add = fl & 4, ib = fl >> 4 & 3, ob = fl & 3;
    int32_t *dst = ob ? bus[ob - 1] : out;
    uint32_t inc = v->base[o], ph = v->ph[o];
    if (v->ams[o] && v->amd) {
      int32_t s = mulq(mulq(mulq(v->amd, dl, 16), 65536 - lv, 16), v->ams[o], 16);  /* Q16 */
      s = s * 6 + ((s * 29) >> 6) - 419365;                                          /* 6.463 s - 6.399, log2 */
      e -= mulq(e, (int32_t)(exp2m(((uint32_t)s & 65535u) << 8) >> 14) >> clampi(-(s >> 16), 0, 15), 16);
    }
    g0 = v->gn[o];
    g1 = gain_of(e);
    if (v->lit && g1 < 8000000) { g1 = mulq(g1, ob ? v->mm : v->mc, 12); if (g1 > 8000000) g1 = 8000000; }
    v->gn[o] = g1;
    if (!(v->fix >> o & 1)) inc = (uint32_t)(((uint64_t)inc * pf) >> 24), inc = pi > 7 ? inc << (pi - 8) : inc >> (8 - pi);
    if (!ob && (g0 > 420 || g1 > 420)) live = 1;
    if (g0 > 290 || g1 > 290) {
      const int32_t *src = ib && has[ib] ? bus[ib - 1] : 0;
      if (!has[ob]) add = 0;
      if (!ob) add = 1;
      dg = (g1 - g0) / N;
      g = g0;
      if (!src && (fl & 192) == 192 && fbv) {
        int32_t f0 = v->f0, f1 = v->f1, y;
        for (i = 0; i < N; i++) {
          uint32_t m = (uint32_t)((f0 >> 1) + (f1 >> 1));
          g += dg;
          m = fbv > 5 ? m << (fbv - 5) : (uint32_t)((int32_t)m >> (5 - fbv));
          y = sinq(ph + m) * (g >> 8);  /* Q29 */
          f0 = f1;
          f1 = y;
          if (!ob) dst[i] += y >> 14; else if (add) dst[i] += y; else dst[i] = y;
          ph += inc;
        }
        v->f0 = f0, v->f1 = f1;
      } else if (!ob) {
        for (i = 0; i < N; i++) {
          g += dg;
          dst[i] += (sinq(src ? ph + ((uint32_t)src[i] << 3) : ph) * (g >> 8)) >> 14;
          ph += inc;
        }
      } else {
        for (i = 0; i < N; i++) {
          int32_t y;
          g += dg;
          y = sinq(src ? ph + ((uint32_t)src[i] << 3) : ph) * (g >> 8);
          dst[i] = add ? dst[i] + y : y;
          ph += inc;
        }
      }
      has[ob] = 1;
    } else {
      if (!add) has[ob] = 0;
      ph += inc * N;
    }
    v->ph[o] = ph;
  }
  return v->down || live;
}

/* ---- drums: kick, brush, rim, hat */
typedef struct { uint8_t on, y, roll; int32_t a, t, e, l, b, f, c, g, w; uint32_t p, q; } drum_t;
static drum_t dr[5];
static void dr_start(int y, int v, int32_t g, int32_t w) {
  drum_t *d = &dr[0];
  int i;
  for (i = 0; i < 5; i++) {
    if (!dr[i].on) { d = &dr[i]; break; }
    if (dr[i].t > d->t) d = &dr[i];
  }
  d->on = 1; d->y = (uint8_t)y; d->roll = y == 1 && v < 70; d->a = v * 258; d->t = 0; d->e = ONE; d->l = d->b = 0;
  d->f = ONE; d->c = ONE; d->p = d->q = 0; d->g = g; d->w = w;
}
static int dr_render(drum_t *d, int32_t *out) {
  static const uint16_t K[5] = {32628, 32490, 31728, 31915, 32610}, F[4] = {1638, 10486, 6554, 31130};
  int32_t i, e = d->e, e1 = (e * K[d->roll ? 4 : d->y]) >> 15, de = e1 - e, f = F[d->y], at = d->roll ? 3969 : d->y == 1 ? 265 : 88;
  uint32_t inc = 4480011u + ((uint32_t)d->f * 208u);  /* 46 Hz and up to 70 more */
  for (i = 0; i < N; i++) {
    int32_t x, n = (int32_t)(rnd() >> 16) - 32768, t = d->t + i;
    if (d->y == 0) {
      d->p += inc;
      x = ((sinq(d->p) * 9) >> 3) + ((n * d->c >> 15) >> 5);
    } else if (d->y == 2) {
      d->p += 166542745u;
      d->q += 110054153u;
      x = (sinq(d->p) * 13 + sinq(d->q) * 9) >> 5;
    } else {
      int32_t h;
      d->l += mulq(f, d->b, 15);
      h = n - d->l - mulq(d->b, 29491, 15);
      d->b += mulq(f, h, 15);
      x = d->y == 3 ? h >> 2 : d->b >> 1;
    }
    x = mulq(x, e + de * i / N, 15);
    if (t < at) x = x * t / at;
    out[i] += (x * (d->a >> 3) >> 12) * 13 >> 3;
  }
  d->t += N;
  d->e = e1;
  d->f = d->f * 31010 >> 15;
  d->c = d->c * 25978 >> 15;
  return d->e > 26;
}

/* ---- the effects */
enum { FX_CUT, FX_RES, FX_DIST, FX_CHO, FX_DEL, FX_TIME, FX_REV, FX_SIZE, FX_N };
static volatile uint8_t fx[FX_N];
static int32_t fx_open;                    /* 0.5: a held key opens the tone, 0..32768 */
static volatile uint8_t fx_dust, fx_tape, fx_space, fx_vol = 64;
#define LINES 23216
static const uint16_t LLEN[8] = {1687, 1949, 2311, 2687, 3061, 3457, 3821, 4243};
static int16_t rv[LINES] POOL, ech[44104] POOL, chb[4096] POOL;
static int16_t wbl[4096], wbr[4096];        /* in RAM, not POOL: the pool was 11 504 bytes too full in the first build for the chip */
static struct {
  int32_t cut, rev, vol, hx, hy, gx, gy, a, b, dp, cr, cl, tl, tr;
  uint32_t cp, wp, fl;
  int32_t ci, di, at[8], lp[8];
} fs;
static volatile int32_t au_peak;
/* 0.4: the room (ambient.h) comes in after the sound's own effects, before the tape. The bloom: the reverb an octave up, back into the
 * reverb, so a chord grows upwards. Two readers at double speed in a short ring, each silent when it jumps */
static int32_t room_l[N], room_r[N];
static volatile uint8_t fx_bloom;
static int16_t shb[4096] POOL;
static struct { uint32_t p; int32_t lp, hp, g; } sh_;
static int16_t scope[96], scope_n;
static inline int16_t s16(int32_t v) { return (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v); }
static int32_t tap(const int16_t *b, int32_t at) {  /* at: place in the ring, Q8 */
  int32_t i = at >> 8, f = at & 255, a = b[i & 4095];
  return (a + (((b[(i + 1) & 4095] - a) * f) >> 8)) * 2;
}

/* Notes add up, and five of them are far too much. Two watchmen turn down what is above the line, at once, and let it up again in
 * under a second. Below the line they do nothing at all, so a note by itself is exactly what it always was. */
typedef struct { int32_t top, g; } watch_t;
static watch_t w_lead = {0, 32768}, w_mix = {0, 32768};
static int32_t watch(watch_t *w, int32_t pk, int32_t line) {  /* the gain to go to, Q15 */
  w->top -= w->top >> 9;
  if (pk > w->top) w->top = pk;
  return w->top <= line ? 32768 : (int32_t)((uint32_t)line * 32768u / (uint32_t)w->top);
}
static int many;                           /* more than one note is held, or the band plays */
static void fx_block(int32_t *out) {
  int32_t i, q, open, a1 = 0, a2 = 0, a3 = 0;
  int32_t dist = fx[FX_DIST], cho = fx[FX_CHO] * 328, del = fx[FX_DEL] * 197, tape = fx_tape, dust = fx_dust, sp = fx_space * 328;
  int32_t fbk = 2867 + 11 * fx[FX_SIZE], dn = clampi(fx[FX_TIME] * 441, 64, 44100), tc = 32768 - 236 * tape;
  int32_t drv = 256 + dist * 36, cdl[2], wow = 0, revin, spin;
  static const int16_t DCOMP[17] = {32767, 23930, 19760, 17212, 15452, 14137, 13107, 12275, 11585, 11000, 10495, 10053, 9663, 9314, 9001, 8716, 8460};
  int32_t dcomp, ml[N], mr[N], pk = 0, g0, g1;
  i = fx[FX_CUT] * 655; if (fx_open && i < 64000) i += mulq(64000 - i, fx_open, 15) * 3 / 5;
  fs.cut += (i - fs.cut) / 20;
  fs.rev += (fx[FX_REV] * 328 - fs.rev) / 20;
  fs.vol += (fx_vol * 410 - fs.vol) / 10;  /* .8 * the sound's own level, Q15 */
  open = fs.cut > 64200;
  if (!open) {
    int32_t c = clampi(fs.cut, 0, 65535), g = (int32_t)(CUT_T[c >> 9] + (((CUT_T[(c >> 9) + 1] - CUT_T[c >> 9]) >> 4) * (uint32_t)(c & 511) >> 5));
    int32_t k = 2097152 - fx[FX_RES] * 18874;
    uint32_t den = 65536u + (uint32_t)mulq(g, g + k, 24);
    a1 = (int32_t)(0xFFFFFFFFu / den << 8);
    a2 = mulq(g, a1, 20);
    a3 = mulq(g, a2, 20);
  }
  q = (drv - 256) * 16 / 3616;  /* 1 / sqrt(drive) */
  dcomp = DCOMP[clampi(q, 0, 16)];
  if (cho) {
    fs.cp += 2181570u;
    cdl[0] = 146765 + ((sinq(fs.cp) * 5645) >> 12);
    cdl[1] = 146765 + ((sinq(fs.cp + 1417339207u) * 5645) >> 12);
  }
  if (tape) {
    fs.wp += 3428181u;
    fs.fl += 38021646u;
    wow = 124186 + ((tape * ((sinq(fs.wp) * 474 + sinq(fs.fl) * 25) >> 15)));
  }
  revin = mulq(fs.rev, 8847, 15);
  sh_.g += (fx_bloom * 180 - sh_.g) / 16;
  if (!fx_bloom && sh_.g < 16) sh_.g = 0;
  spin = mulq(sp, 18022, 15);
  for (i = 0; i < N; i++) { q = lead[i] >> 2; if (q < 0) q = -q; if (q > pk) pk = q; }
  g0 = w_lead.g; g1 = w_lead.g = watch(&w_lead, pk, 27853);
  if (g0 != 32768 || g1 != 32768) for (i = 0; i < N; i++) lead[i] = mulq(lead[i], g0 + (g1 - g0) * (i < 16 ? i : 16) / 16, 15);
  pk = 0;
  for (i = 0; i < N; i++) {
    int32_t x = lead[i] >> 2, l, r, d, gx, sx = sendb[i] >> 2, sum = 0, inp, wl = 0, wr = 0, o[8], ci = fs.ci;
    fs.hy = fs.hy + ((x - fs.hx) * 16) - (fs.hy >> 8);  /* slow drift out, Q19 */
    fs.hx = x;
    x = fs.hy >> 4;
    if (dist > 1) x = mulq(tanhq(mulq(x, drv, 8)), dcomp, 15);
    if (!open) {
      int32_t v3 = x * 256 - fs.b, v1 = mulq(a1, fs.a, 24) + mulq(a2, v3, 24), v2 = fs.b + mulq(a2, fs.a, 24) + mulq(a3, v3, 24);
      fs.a = 2 * v1 - fs.a;
      fs.b = 2 * v2 - fs.b;
      x = v2 >> 8;
    }
    chb[ci] = s16(x >> 1);
    l = r = x;
    if (cho) {
      int32_t dry = mulq(x, 32768 - (cho * 77 >> 8), 15), c7 = cho * 179 >> 8;
      l = dry + mulq(tap(chb, (ci + 4096) * 256 - cdl[0]), c7, 15);
      r = dry + mulq(tap(chb, (ci + 4096) * 256 - cdl[1]), c7, 15);
    }
    q = fs.di - dn;
    d = ech[q < 0 ? q + 44104 : q] * 2;
    fs.dp += ((d - fs.dp) * 90) / 256;
    d = fs.dp;
    gx = band[i] >> 2;
    fs.gy = fs.gy + ((gx - fs.gx) * 16) - (fs.gy >> 9);
    fs.gx = gx;
    gx = fs.gy >> 4;
    ech[fs.di] = s16(((l + r) / 2 + mulq(sx, 11469, 15) + mulq(d, 14746, 15)) / 2);
    if (++fs.di >= 44104) fs.di = 0;
    q = mulq(d, del, 15);
    l = mulq(l + q, fs.vol, 15);
    r = mulq(r + q, fs.vol, 15);
    {
      const int16_t *b = rv;
      for (q = 0; q < 8; q++) { o[q] = b[fs.at[q]] * 2; sum += o[q]; b += LLEN[q]; }
    }
    sum >>= 2;
    inp = mulq(l + r, revin, 15) + mulq(sx, spin, 15);
    if (sh_.g) {
      uint32_t p = sh_.p & 2047u, p2 = (p + 1024u) & 2047u;
      int32_t a = shb[(sh_.p - 2048u + p) & 4095u], c = shb[(sh_.p - 2048u + p2) & 4095u], wa = p < 1024u ? (int32_t)p : 2048 - (int32_t)p;
      a = (a * wa + c * (1024 - wa)) >> 10;
      sh_.lp += ((a * 16 - sh_.lp) * 5) >> 4;
      inp += mulq(sh_.lp, sh_.g, 18);
    }
    {
      int16_t *b = rv;
      for (q = 0; q < 8; q++) {
        int32_t t = ((o[q] - sum) * fbk) >> 6, v;
        fs.lp[q] += ((t - fs.lp[q]) >> 8) * 107;
        v = fs.lp[q] / 64 + (q & 1 ? -inp : inp);
        b[fs.at[q]] = s16(v / 2);
        if (++fs.at[q] >= LLEN[q]) fs.at[q] = 0;
        b += LLEN[q];
        if (q & 1) wl += o[q]; else wr += o[q];
      }
    }
    if (sh_.g) { int32_t m = (wl + wr) >> 2; sh_.hp += ((m * 16 - sh_.hp) * 6) >> 8; shb[sh_.p & 4095u] = s16((m - (sh_.hp >> 4)) >> 1); }
    sh_.p++;
    q = mulq(d, sp, 15) * 31 >> 8;
    l += wl + gx + q;
    r += wr + gx + q;
    l += room_l[i];
    r += room_r[i];
    if (dust) {
      uint32_t z = rnd();
      if ((z >> 8) < (uint32_t)(dust * dust) * 1480u >> 10) { z = rnd(); fs.cr = ((int32_t)(z & 65535u) - 32768) * (int32_t)(38 + (z >> 16) % 154u) >> 8; }
      fs.cr = fs.cr * 210 / 256;
      fs.cl += (((int32_t)(z >> 16) - 32768 - fs.cl) * 31) >> 8;
      q = ((fs.cr * 115 >> 8) + (fs.cl * 6 >> 8)) * dust / 100;
      l += q;
      r += q * 13 >> 4;
    }
    ml[i] = l; mr[i] = r;
    if (l < 0) l = -l;
    if (r < 0) r = -r;
    if (l > pk) pk = l;
    if (r > pk) pk = r;
    fs.ci = (ci + 1) & 4095;
  }
  fs.ci = (fs.ci - N) & 4095;                /* once more, now that the loudest moment is known: the tape, and out */
  g0 = w_mix.g; g1 = w_mix.g = watch(&w_mix, pk, many ? 31000 : 44500);
  for (i = 0; i < N; i++) {
    int32_t l = ml[i], r = mr[i], ci = fs.ci;
    if (g0 != 32768 || g1 != 32768) { q = g0 + (g1 - g0) * (i < 16 ? i : 16) / 16; l = mulq(l, q, 15); r = mulq(r, q, 15); }
    wbl[ci] = s16(l >> 1);
    wbr[ci] = s16(r >> 1);
    if (tape) {
      l = tap(wbl, (ci + 4096) * 256 - wow);
      r = tap(wbr, (ci + 4096) * 256 - wow);
      fs.tl += mulq(l - fs.tl, tc, 15);
      fs.tr += mulq(r - fs.tr, tc, 15);
      l = tanhq(fs.tl + fs.tl * tape / 100);
      r = tanhq(fs.tr + fs.tr * tape / 100);
    }
    fs.ci = (ci + 1) & 4095;
    l = tanhq(mulq(l, 36127, 15));  /* .7 * .7 * 1.5 * 1.5, as the web version at its own volume. MASTER does the rest */
    r = tanhq(mulq(r, 36127, 15));
    out[2 * i] += l;
    out[2 * i + 1] += r;
    if (!(i & 7) && scope_n < 96) scope[scope_n++] = (int16_t)l;
  }
}
static void fx_init(void) { fs.cut = 65500; }
