/* The band: eight tracks of sixteen steps that follow the chords you hold. It runs in audio(), so it keeps time whatever
 * the screen is doing. loop() only sends it orders (the queue below) and changes the numbers in G. */
enum { KICK, BRUSH, RIM, HAT, BASS, KEYS, PAD, AIR };
typedef struct { uint8_t c[16], h[16], k[16]; int8_t p, o; uint8_t l, m; } trk_t;  /* chance, length, own note; sound, octave, level, mute */
typedef struct {
  uint8_t bpm, key, swing, dust, tape, space, dens, evo, col, strum, build, spare;
  trk_t t[8];
  uint16_t loop[64];  /* four bars of chords: (root + 1) << 12 | a bit for every key held with it */
} groove_t;
static groove_t G;
static volatile uint8_t gi;  /* the style */
typedef struct { uint16_t id; uint8_t n, bass, ks[6], third, fifth, seventh, ninth; } chord_t;
static chord_t CC;           /* sounds now: id 0 none */
static volatile uint8_t by_hand, playing, rec_on, asked, bar, gs, now64, rest[8];
static volatile int32_t heat;  /* Q16: how far the band has grown */
static volatile uint8_t ev_hit, ev_kick, ev_key;
static volatile uint32_t melody_step;
static uint8_t base0[8][16], base_ok;
static uint8_t hush;        /* a chord was struck just before the beat: the beat does not strike it again */
static int32_t gt, struck = 99999, rec1 = -1, last_key;  /* samples to the next step; samples since a chord was struck */

/* orders from loop() */
enum { Q_ON, Q_OFF, Q_CHORD, Q_LET, Q_PLAY, Q_STOP, Q_PANIC, Q_FRESH, Q_RECALC };
static volatile uint32_t oq[32];
static volatile uint32_t oq_w, oq_r;
static uint8_t cur_patch[156];
static void order(int what, uint32_t a, uint32_t b) {
  if (oq_w - oq_r < 32u) { oq[oq_w & 31u] = (uint32_t)what << 28 | a << 8 | b; oq_w++; }
}

/* what will sound a little later */
typedef struct { int32_t in; uint8_t what, key, vel, trk; int32_t dur, g, w; } evt_t;
static evt_t ev[24];
static void later(int32_t in, int what, int key, int vel, int trk, int32_t dur, int32_t g, int32_t w) {
  int i;
  for (i = 0; i < 24; i++)
    if (!ev[i].what) {
      ev[i].in = in; ev[i].what = (uint8_t)what; ev[i].key = (uint8_t)key; ev[i].vel = (uint8_t)vel; ev[i].trk = (uint8_t)trk;
      ev[i].dur = dur; ev[i].g = g; ev[i].w = w;
      return;
    }
}

static const uint8_t MINOR_T[36] = {3,7,10, 4,7,11, 3,6,10, 4,7,11, 3,7,10, 3,7,10, 3,6,9, 3,7,10, 4,7,11, 3,6,10, 4,7,10, 3,6,9};
static const uint8_t MAJOR_T[36] = {4,7,11, 4,7,11, 3,7,10, 4,7,11, 3,7,10, 4,7,11, 3,6,10, 4,7,10, 4,7,11, 3,7,10, 4,7,11, 3,6,10};
static int fit(int pc) { return 57 + (pc + 1200 - 57) % 12; }
static void chord_of(chord_t *c, uint32_t id) {
  int root = (int)(id >> 12) - 1, pc = (root + 5) % 12, i, j, n = 0, s7 = G.col > 0, nine = G.col > 1 ? 14 : 0;
  const uint8_t *q = (STYLES[gi].major ? MAJOR_T : MINOR_T) + 3 * ((pc - G.key % 12 + 12) % 12);
  int t = q[0], f = q[1], v = q[2], ks[6];
  c->id = (uint16_t)id;
  c->n = 0;
  if (!id) return;
  for (i = 0; i < 12; i++)
    if ((id >> i & 1u) && i != root) {
      int d = (i - root + 12) % 12;
      if (d >= 3 && d <= 5) t = d;
      else if (d == 7) t = 0, f = 7;
      else if (d == 6 || d == 8) f = d;
      else if (d > 8) v = d, s7 = 1;
      else nine = d == 2 ? 14 : 13;
    }
  if (!(s7 && nine)) ks[n++] = fit(pc);
  if (t) ks[n++] = fit(pc + t);
  if (!(s7 && nine && f == 7 && t)) ks[n++] = fit(pc + f);
  if (s7) ks[n++] = fit(pc + v);
  if (nine) { ks[n] = fit(pc + nine); if (ks[n] < 63) ks[n] += 12; n++; }
  for (i = 1; i < n; i++)
    for (j = i; j > 0 && ks[j] < ks[j - 1]; j--) { int x = ks[j]; ks[j] = ks[j - 1]; ks[j - 1] = x; }
  for (i = 0; i < n; i++)
    if (!i || ks[i] != ks[i - 1]) c->ks[c->n++] = (uint8_t)ks[i];
  c->bass = (uint8_t)(41 + (pc - 41 + 120) % 12);
  c->third = (uint8_t)t; c->fifth = (uint8_t)f; c->seventh = (uint8_t)(s7 ? v : 0); c->ninth = (uint8_t)nine;
}

static int32_t step_len(void) { return 661500 / (G.bpm ? G.bpm : 60); }
static void band_let_go(void) {  /* every note the band holds, and those on their way, but not the drums */
  int i;
  for (i = 0; i < MAXV; i++) if (vo[i].on && vo[i].band) v_off(&vo[i]);
  for (i = 0; i < 24; i++) if (ev[i].what == 2) ev[i].what = 0;
}
static int till(const trk_t *T) {
  int n;
  for (n = 1; n < 16; n++) if (T->c[(gs + n) & 15]) return n;
  return 16;
}
static int32_t lvl(int tr, int32_t q) { int p = G.t[tr].p; return G.t[tr].l * (p < 0 ? 64 : VOL_T[p]) * q >> 6; }  /* q: Q12 / 100 */
static void play_trk(int tr, const uint8_t *ks, int n, int up, int vel, int32_t q, int32_t w, int32_t gap) {
  trk_t *T = &G.t[tr];
  int j, s = till(T);
  if (T->m || !T->l || T->p < 0) return;
  if (tr == BASS && s > 4) s = 4;
  for (j = 0; j < n; j++) later(j * gap, 2, clampi(ks[j] + up + T->o * 12, 20, 108), vel, tr, s * step_len(), lvl(tr, q), w);
}
static void keep(int d) {
  int i = ((bar & 3) * 16 + (gs & 15) + d + 64) & 63;
  if (rec1 < 0) rec1 = 0;
  G.loop[i] = by_hand ? CC.id : 0;
}
static int looped(void) { int i; for (i = 0; i < 64; i++) if (G.loop[i]) return 1; return 0; }
static void strike(uint32_t id, int hand) {
  uint8_t top, b, i, air = 0;
  chord_of(&CC, id);
  by_hand = (uint8_t)hand;
  asked = 0;
  band_let_go();
  struck = 0;
  hush = hand && gt < step_len() * 6 / 10;
  if (hand && heat < 19660) heat = 19660;
  b = CC.bass;
  top = CC.ks[CC.n - 1];
  play_trk(BASS, &b, 1, 12, 84, 33, 492, 0);
  play_trk(PAD, CC.ks, CC.n, 0, 72, 13, 2253, G.strum * 71);
  for (i = 0; i < 16; i++) air |= G.t[AIR].c[i];
  if (air) play_trk(AIR, &b, 1, 12, 72, 23, 2253, 0);
  if (hand) play_trk(KEYS, &top, 1, 12, 62, 23, 2662, 0);
  ev_hit = 255; ev_key = CC.ks[0]; melody_step++;
  if (hand && rec_on) keep(gt * 2 > step_len() ? -1 : 0);
}
/* the same chord with another colour in it: only the notes that are new sound, and only those that are gone stop */
static int in_chord(const chord_t *c, int k) { int i; for (i = 0; i < c->n; i++) if (c->ks[i] == k) return 1; return 0; }
static void recolour(uint32_t id) {
  chord_t was = CC;
  uint8_t fresh[6];
  int i, n = 0, o = G.t[PAD].o * 12;
  if (!CC.id || CC.id >> 12 != id >> 12) { strike(id, 1); return; }
  chord_of(&CC, id);
  by_hand = 1;
  for (i = 0; i < MAXV; i++) if (vo[i].on && vo[i].band && vo[i].trk == PAD && !in_chord(&CC, vo[i].key - o)) v_off(&vo[i]);
  for (i = 0; i < 24; i++) if (ev[i].what == 2 && ev[i].trk == PAD && !in_chord(&CC, ev[i].key - o)) ev[i].what = 0;
  for (i = 0; i < CC.n; i++) if (!in_chord(&was, CC.ks[i])) fresh[n++] = CC.ks[i];
  play_trk(PAD, fresh, n, 0, 68, 13, 2253, G.strum * 71);
  if (rec_on) keep(gt * 2 > step_len() ? -1 : 0);
}
static void let_go(void) { if (!CC.id) return; CC.id = 0; CC.n = 0; by_hand = 0; band_let_go(); }

static void evolve(void) {  /* it drifts by itself, so no two minutes are the same */
  static const uint8_t W[7] = {1, 2, 3, 4, 5, 5, 5};
  int i, j;
  if (!base_ok) { for (i = 0; i < 8; i++) for (j = 0; j < 16; j++) base0[i][j] = G.t[i].c[j]; base_ok = 1; }
  if (rndi(100) < G.evo) {
    int tr = W[rndi(7)];
    trk_t *T = &G.t[tr];
    i = rndi(16);
    if (!T->l) return;
    if (rndi(2)) T->c[i] = base0[tr][i];
    else if (!(tr == BASS && !(i & 3))) { T->c[i] = (uint8_t)(T->c[i] ? (T->c[i] > 3 ? T->c[i] - 3 : 0) : 2 + rndi(4)); T->h[i] = (uint8_t)(tr > 4 ? 1 + rndi(3) : 1); }
  }
  if (!(bar & 3))
    for (j = 0; j < 6; j++) {
      if (rest[j]) rest[j]--;
      else if ((j == 0 || j == 2 || j == 3 || j == 5) && rndi(1000) < G.evo * 3) rest[j] = (uint8_t)(1 + rndi(2));
    }
}

static void step(void) {
  int i = gs & 15, tr, tonal = CC.id != 0;
  int32_t L = step_len(), t0 = ((i & 1) ? (G.swing - 50) * 2 * L / 100 : 0) + rndi(200), grow, dl;
  now64 = (uint8_t)((bar & 3) * 16 + i);
  if (rec_on && rec1 >= 0) { if (by_hand || rec1 < 64) keep(0); if (rec1 < 9999) rec1++; }
  if (!by_hand && looped()) {
    uint32_t w = G.loop[now64];
    if (w != CC.id) { if (w) strike(w, 0); else let_go(); tonal = 0; }
  }
  if (CC.id) { heat += 6553600 / (1600 * 5 + 320 - G.build * 64); if (heat > 65536) heat = 65536; }
  else { heat -= 4681; if (heat < 0) heat = 0; if (!heat) return; }
  grow = 256 - G.build * 2 + ((heat >> 8) * G.build * 11 / 1000);           /* Q8 */
  dl = CC.id ? 2458 + ((heat > 40960 ? 65536 : heat * 8 / 5) >> 5) * 4 / 5 : heat >> 4;  /* Q12 */
  for (tr = 0; tr < 8; tr++) {
    static const uint16_t DG[4] = {145, 320, 170, 260}, DW[4] = {164, 1843, 3277, 1229};
    trk_t *T = &G.t[tr];
    int c = T->c[i], soft = 0, vel;
    int32_t O = T->o * 12, dur = T->h[i] * L;
    if (T->m || !T->l || rest[tr]) continue;
    if (!c) {
      if ((tr == HAT || (tr == BRUSH && (i & 1))) && heat > 45875 && rndi(1000) < (heat - 40632) * G.build / 65536 * (tr == HAT ? 8 : 4)) soft = 1;
      else continue;
    }
    if (tr > 3 && (!tonal || struck < 5733 || hush)) continue;
    if (!soft && c < 9) {
      int32_t pr = c * (35 + G.dens * 13 / 10) * 10 / 9;  /* of a thousand */
      if (tr < 4 || tr == KEYS) pr = pr * grow >> 8;
      if (rndi(1000) > pr) continue;
    }
    if (c == 9 && G.dens < 25 && tr < 4 && rndi(100) > G.dens * 3 + 30) continue;
    vel = (i & 3 ? 66 : 82) + rndi(20);
    if (soft) vel = vel * 9 / 16;
    if (tr < 4) { later(t0, 1, tr, vel, tr, 0, (dl * T->l / 100) * DG[tr] / 100, DW[tr]); continue; }
    if (tr == BASS) {
      int k = T->k[i] ? T->k[i] : CC.bass + 12 + (!(i & 7) || rndi(10) < 7 ? 0 : 7);
      later(t0, 2, clampi(k + O, 20, 108), vel, tr, dur * 15 / 16, lvl(tr, 33), 492);
    } else if (tr == KEYS) {
      int k = T->k[i], z = 8;
      while (!T->k[i] && z--) {
        k = CC.ks[rndi(CC.n)] + (rndi(2) ? 12 : 0);
        if (k < G.key + 10 || k > G.key + 27) continue;
        if (G.key < 49) k += 12;
        if (k != last_key || rndi(10) < 2) break;
      }
      last_key = k;
      later(t0, 2, clampi(k + O, 20, 108), vel, tr, dur * 15 / 16, lvl(tr, 33), 2662);
    } else if (tr == PAD) {
      int j;
      if (T->k[i]) later(t0, 2, clampi(T->k[i] + O, 20, 108), vel - 8, tr, dur, lvl(tr, 13), 2253);
      else for (j = 0; j < CC.n; j++) later(t0 + j * 1323, 2, clampi(CC.ks[j] + O, 20, 108), vel - 8, tr, dur, lvl(tr, 13), 2253);
    } else later(t0, 2, clampi(CC.bass + 12 + O, 20, 108), vel, tr, dur, lvl(tr, 23), 2253);
  }
  hush = 0;
}

static void lead_off(int key) { int i; for (i = 0; i < MAXV; i++) if (vo[i].on && !vo[i].band && vo[i].key == key) v_off(&vo[i]); }
static void obey(void) {
  while (oq_r != oq_w) {
    uint32_t q = oq[oq_r & 31u], a = q >> 8 & 0xFFFFFu, b = q & 255u;
    int i;
    oq_r++;
    switch (q >> 28) {
      case Q_ON: lead_off((int)a); v_start(cur_patch, (int)a, (int)b); ev_hit = 255; ev_key = (uint8_t)a; melody_step++; break;
      case Q_OFF: lead_off((int)a); break;
      case Q_CHORD:
        if (!playing) break;
        if (heat <= 0 && !looped()) { gs = 0; bar = 0; gt = 512; }  /* the first bar starts when you do */
        if (b == 2 && by_hand) recolour(a); else strike(a, 1);
        break;
      case Q_LET: if (by_hand) let_go(); break;
      case Q_RECALC: if (CC.id) strike(CC.id, by_hand); break;
      case Q_PLAY: playing = 1; gs = 0; bar = 0; gt = 3528; heat = 0; CC.id = 0; by_hand = 0; rec1 = -1; asked = !looped(); for (i = 0; i < 8; i++) rest[i] = 0; break;
      case Q_STOP: playing = 0; CC.id = 0; by_hand = 0; heat = 0; band_let_go(); for (i = 0; i < 24; i++) ev[i].what = 0; break;
      case Q_PANIC: for (i = 0; i < MAXV; i++) if (vo[i].on && !vo[i].band) v_off(&vo[i]); break;
      case Q_FRESH: base_ok = 0; rec1 = -1; break;
      default: break;
    }
  }
}

static void band_block(void) {  /* 64 frames of time */
  int i;
  obey();
  if (struck < 99999) struck += N;
  if (playing) {
    gt -= N;
    if (gt <= 0) {
      gt += step_len();
      step();
      gs++;
      if (gs == 16) { gs = 0; bar++; evolve(); }
    }
  }
  for (i = 0; i < 24; i++) {
    evt_t *e = &ev[i];
    if (!e->what || (e->in -= N) > 0) continue;
    if (e->what == 1) { dr_start(e->key, e->vel, e->g, e->w); if (e->key == KICK) ev_kick = 255; }
    else {
      int p = G.t[e->trk].p;
      voice_t *v = v_start(BANK[p < 0 ? 10 : p & 15], e->key, e->vel);
      v->band = 1; v->trk = e->trk; v->left = e->dur / N; v->g = e->g; v->w = e->w;
      if (e->trk == KEYS) { ev_hit = 255; ev_key = e->key; melody_step++; } else if (e->trk != PAD || ev_hit < 115) { if (ev_hit < 115) ev_hit = 115; }
    }
    e->what = 0;
  }
}

void audio(int32_t *out, uint32_t frames) {
  uint32_t t0 = micros(), us, at;
  static int32_t calm;
  for (at = 0; at + N <= frames; at += N) {
    int i, j;
    band_block();
    for (i = 0; i < N; i++) lead[i] = band[i] = sendb[i] = 0;
    for (i = 0; i < MAXV; i++) {
      voice_t *v = &vo[i];
      if (!v->on) continue;
      if (!v->band) { v->on = (uint8_t)v_render(v, lead); continue; }
      for (j = 0; j < N; j++) vbuf[j] = 0;
      if (v->left >= 0 && !v->left--) v_off(v);
      v->on = (uint8_t)v_render(v, vbuf);
      for (j = 0; j < N; j++) { int32_t x = mulq(vbuf[j], v->g, 12); band[j] += x; sendb[j] += mulq(x, v->w, 12); }
    }
    for (i = 0; i < 5; i++) {
      drum_t *d = &dr[i];
      if (!d->on) continue;
      for (j = 0; j < N; j++) vbuf[j] = 0;
      d->on = (uint8_t)dr_render(d, vbuf);
      for (j = 0; j < N; j++) { int32_t x = mulq(vbuf[j], d->g, 12); band[j] += x; sendb[j] += mulq(x, d->w, 12); }
    }
    for (i = j = 0; i < MAXV; i++) j += vo[i].on && vo[i].down && !vo[i].band;
    many = j > 1 || CC.id != 0;
    fx_block(out + 2 * at);
  }
  /* a safety catch: if a block takes too long, play fewer notes at once instead of crackling */
  us = micros() - t0;
  au_load += ((int32_t)us - au_load) / 8;
  if (us > 4500u) { if (vmax > 6) vmax--; calm = 0; }
  else if (us < 3300u && ++calm > 170) { if (vmax < 12) vmax++; calm = 0; }
}
