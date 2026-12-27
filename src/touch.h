/* THE TOUCH (0.5): one press lights a chord that grows and stays. The same key puts it out, another takes over, or lies on top (STACK).
 * Hold the key and the chord swells. A little later the synth answers with a few notes of its own out of the chord, and the room wakes.
 * Everything lands in the scale that is chosen. Runs in loop(). The sound of it is in engine.h (lit, mc, mm) and ambient.h (obey). */

/* ---- the scales. A bit for each semitone above the key */
#define SCALES 11
#define SC_CHROM 9                       /* from here on every key is its own */
static const char *const SCN[SCALES] = {"MINOR", "DORIAN", "PHRYGIAN", "HARMONIC", "MINOR 5", "MAJOR", "LYDIAN", "MAJOR 5", "WHOLE", "ALL MIN", "ALL MAJ"};
static const char *const SCL[SCALES] = {"MINOR", "DORIAN", "PHRYGIAN", "HARMONIC MINOR", "FIVE NOTES, MINOR", "MAJOR", "LYDIAN", "FIVE NOTES, MAJOR", "WHOLE TONES", "CHROMATIC, MINOR CHORDS", "CHROMATIC, MAJOR CHORDS"};
static const uint16_t SCM[SCALES] = {0x5AD, 0x6AD, 0x5AB, 0x9AD, 0x4A9, 0xAB5, 0xAD5, 0x295, 0x555, 0xFFF, 0xFFF};
static int in_scale(int k) { return SCM[G.scale] >> ((k + 120 - G.key) % 12) & 1; }
static int snap(int k) { int d; if (synth) return k; for (d = 0; d < 6; d++) { if (in_scale(k - d)) return k - d; if (in_scale(k + d)) return k + d; } return k; }

/* ---- a chord on a note of the scale, wide, in the order the notes matter: root, fifth, third, seventh, ninth */
static int first_of(int r, const int8_t *c) { for (; *c; c++) if (G.scale >= SC_CHROM || in_scale(r + *c)) return *c; return 0; }
static int chord_on(int r, int want, uint8_t *ks) {
  static const int8_t T3[] = {3, 4, 5, 2, 0}, T4[] = {4, 3, 5, 2, 0}, F_MIN[] = {7, 8, 5, 9, 0}, F_MAJ[] = {7, 5, 9, 8, 0}, S_MIN[] = {10, 9, 2, 5, 0}, S_MAJ[] = {11, 9, 10, 2, 0}, N9[] = {2, 5, 9, 0};
  int t = first_of(r, G.scale == SC_CHROM ? T3 : T4), f = first_of(r, t == 3 ? F_MIN : F_MAJ), s = first_of(r, t == 4 ? S_MAJ : S_MIN), n9 = first_of(r, N9);
  int v[5], i, j, n = 0;
  v[0] = 0; v[1] = f; v[2] = t + 12; v[3] = s == f ? 0 : s; v[4] = n9 == f || n9 == s ? 0 : n9 + 12;
  while (r > 84) r -= 12;
  while (r < 28) r += 12;
  for (i = 0; i < want && i < 5; i++) {
    int k = r + v[i], bad = 0;
    if (i && !v[i]) continue;
    while (k > 88) k -= 12;
    for (j = 0; j < n; j++) if (ks[j] == k || ks[j] - k == 1 || k - ks[j] == 1) bad = 1;
    if (bad) { bad = 0; k += k - 12 >= 40 ? -12 : 12; for (j = 0; j < n; j++) if (ks[j] == k || ks[j] - k == 1 || k - ks[j] == 1) bad = 1; }
    if (!bad) ks[n++] = (uint8_t)k;
  }
  return n;
}

/* ---- what is lit: up to four chords, and the notes they add up to */
enum { M_ONE, M_STACK, M_MELODY };
static const char *const MODEN[3] = {"ONE CHORD", "STACK", "MELODY"};
typedef struct { uint8_t on, key, root, n, ks[5], sw; uint32_t from; } lit_t;
static lit_t ch[4];
static struct { uint8_t key, on, want, sw; uint32_t due; } ln[24];
static int mode, relight_all, lit_dirty;
static uint8_t bend_;                    /* aftertouch or the mod wheel, 0..127 */
static uint32_t touch_t, relight_at;
static uint32_t dn_t[128];               /* since when a key is down, 0 it is not */
static uint8_t dn_was[128], dn_mel[128]; /* it lay on a chord that was already lit; the melody note it holds */
static int fingers;
#define CALM 8000u                       /* so long after the last touch the silence begins */
#define LONG 350u                        /* a press longer than this is a hold */
static void touched(void) { touch_t = now ? now : 1; }
static int lit_count(void) { int i, n = 0; for (i = 0; i < 4; i++) n += ch[i].on; return n; }
static int newest(void) { int i, b = -1; for (i = 0; i < 4; i++) if (ch[i].on && (b < 0 || (int32_t)(ch[i].from - ch[b].from) > 0)) b = i; return b; }
static int oldest(void) { int i, b = -1; for (i = 0; i < 4; i++) if (ch[i].on && (b < 0 || (int32_t)(ch[i].from - ch[b].from) < 0)) b = i; return b; }
static int all_notes(uint8_t *u) {       /* the notes of every chord, each once */
  int i, j, q, n = 0;
  for (i = 0; i < 4; i++) if (ch[i].on) for (j = 0; j < ch[i].n; j++) {
    for (q = 0; q < n && u[q] != ch[i].ks[j]; q++) {}
    if (q == n) u[n++] = ch[i].ks[j];
  }
  return n;
}
static void lit_plan(void) {             /* the chords again, thinner if they are too many: three voices stay free for the melody and the answers */
  uint8_t u[20];
  int i, j, L = G.chord, n, cap = clampi(vmax - 3, 3, 9);
  for (;;) {
    for (i = 0; i < 4; i++) if (ch[i].on) { ch[i].root = (uint8_t)snap(ch[i].key); ch[i].n = (uint8_t)chord_on(ch[i].root, L, ch[i].ks); }
    n = all_notes(u);
    if (n <= cap) break;
    if (L > 2) L--; else ch[oldest()].on = 0;
  }
  for (i = 0; i < 24; i++) ln[i].want = 0;
  for (j = 0; j < n; j++) {
    int b = -1;
    for (i = 0; i < 24; i++) if (ln[i].key == u[j]) { b = i; break; }
    if (b < 0) { for (i = 0; i < 24; i++) if (!ln[i].key) { b = i; break; } if (b < 0) { lit_dirty = 1; return; } ln[b].key = u[j]; ln[b].on = 0; ln[b].due = now + (uint32_t)j * 40u; }
    ln[b].want = 1;
  }
}
/* the notes one by one on their way to the sound. If the queue is full they wait, so none is ever left hanging */
static void lit_run(void) {
  int i, j, q;
  if (relight_at && (int32_t)(now - relight_at) >= 0) { relight_at = 0; relight_all = 1; }
  if (relight_all) { if (order(Q_DARK, 0, 0)) { relight_all = 0; for (i = 0; i < 24; i++) if (ln[i].on) { ln[i].on = 0; ln[i].due = now; if (!ln[i].want) ln[i].key = 0; } } }
  if (lit_dirty) { lit_dirty = 0; lit_plan(); }
  for (i = 0; i < 4; i++) ch[i].sw = 0;
  for (j = 0; j < 128; j++) if (dn_t[j] && !dn_mel[j] && now - dn_t[j] > LONG) for (i = 0; i < 4; i++) if (ch[i].on && ch[i].key == j) ch[i].sw = 1;
  for (i = 0; i < 24; i++) {
    if (!ln[i].key) continue;
    if (!ln[i].want) { if (!ln[i].on || order(Q_OUT, ln[i].key, 0)) { if (ln[i].on) midi_send(0x80, ln[i].key, 0); ln[i].key = 0; ln[i].on = 0; } continue; }
    if (!ln[i].on && (int32_t)(now - ln[i].due) >= 0 && order(Q_LIT, ln[i].key, 92)) { ln[i].on = 1; midi_send(0x90, ln[i].key, 92); }
    ln[i].sw = 0;
    for (q = 0; q < 4; q++) if (ch[q].on && ch[q].sw) for (j = 0; j < ch[q].n; j++) if (ch[q].ks[j] == ln[i].key) ln[i].sw = 100;
    if (bend_ * 100 / 127 > ln[i].sw) ln[i].sw = (uint8_t)(bend_ * 100 / 127);
    sw_note[ln[i].key] = (uint8_t)(ln[i].sw * G.swell / 100);
  }
}
static void all_out(void) { int i; for (i = 0; i < 4; i++) ch[i].on = 0; lit_dirty = 1; }

/* ---- the answer: a few notes of its own, never the same phrase twice */
static struct { uint8_t left, last, first, key, room; uint32_t due, end, wake; uint8_t src[24], n; } an;
static void answer_soon(int r) {         /* r: the note it answers to */
  uint8_t ks[24];
  int i, j, n = 0, k;
  if (synth) { an.left = 0; an.n = 0; an.room = 0; return; }
  if (G.wake && (int)(random32() % 100u) < G.wake * 2) { an.room = 1; an.wake = now + 1500u + random32() % 1400u; }
  if (!G.answer) { an.left = 0; an.n = 0; return; }
  n = lit_count() && mode != M_MELODY ? chord_on(r, 5, ks) : lit_count() ? all_notes(ks) : chord_on(r, 4, ks);
  an.n = 0;
  for (k = 67; k < 97 && an.n < 24; k++) for (i = 0; i < n; i++) if (ks[i] % 12 == k % 12) { for (j = 0; j < an.n && an.src[j] != k; j++) {} if (j == an.n) an.src[an.n++] = (uint8_t)k; break; }
  an.left = (uint8_t)(1 + G.answer / 34 + (int)(random32() % (uint32_t)(2 + G.answer / 34)));
  an.due = now + 850u + random32() % 450u;
  an.last = 255;
}
static void answering(void) {
  int i, c, k;
  if (an.room && (int32_t)(now - an.wake) >= 0) { if (order(Q_WAKE, G.wake, 0)) an.room = 0; }
  if (!an.n || !G.answer || (int32_t)(now - an.due) < 0) return;
  if (!an.left) {                        /* long after, while the chord still lies there, another thought */
    if (!lit_count()) { an.n = 0; return; }
    an.left = (uint8_t)(1 + random32() % (uint32_t)(1 + G.answer / 25)); an.last = 255;
  }
  c = (int)(random32() % an.n);
  if (an.last < an.n) {                  /* mostly small steps, sometimes a leap, never the same note again */
    if (random32() % 4u) { c = an.last + (random32() & 1u ? 1 : -1) * (int)(1u + random32() % 2u); if (c < 0 || c >= an.n) c = 2 * an.last - c; }
    if (c < 0 || c >= an.n || c == an.last) c = (an.last + 1) % an.n;
  } else { if (an.src[c] == an.first) c = (c + 1 + (int)(random32() % 3u)) % an.n; an.first = an.src[c]; }
  an.last = (uint8_t)c;
  k = an.src[c];
  i = 9 + (int)(random32() % 16u);       /* tenths of a second */
  if (order(Q_ANSWER, (uint32_t)k | (uint32_t)i << 7, 90u + random32() % 80u)) { an.key = (uint8_t)k; an.end = now + (uint32_t)i * 100u; }
  an.left--;
  if (an.left) an.due = now + (random32() % 3u ? 420u : 1100u) + random32() % 700u;
  else an.due = now + (uint32_t)(110 - G.answer) * 420u + 7000u + random32() % 9000u;
}

/* ---- a key goes down, a key comes up: from the panel or from MIDI */
static void retune(void) { lit_dirty = 1; an.left = 0; an.n = 0; if (newest() >= 0) { uint8_t w = G.wake; G.wake = 0; answer_soon(snap(ch[newest()].key)); G.wake = w; } }
static void press(int k, int vel) {
  int r = snap(k), i, b = -1;
  touched();
  if (dn_t[k]) return;
  dn_t[k] = now ? now : 1; dn_was[k] = 0; dn_mel[k] = 0;
  fingers++; presses++;
  if (mode == M_MELODY) {
    dn_mel[k] = (uint8_t)r;
    if (!arp) { ton(r, vel); remember(r, vel); }
    if (!arp || !an.left) answer_soon(r);
    return;
  }
  for (i = 0; i < 4; i++) if (ch[i].on && (ch[i].key == k || ch[i].root == r)) { ch[i].key = (uint8_t)k; dn_was[k] = 1; return; }  /* let go soon: out. Hold: it swells */
  if (mode == M_ONE) for (i = 0; i < 4; i++) ch[i].on = 0;
  for (i = 0; i < 4; i++) if (!ch[i].on) { b = i; break; }
  if (b < 0) b = oldest();
  ch[b].on = 1; ch[b].key = (uint8_t)k; ch[b].from = now;
  lit_plan();
  ev_key = (uint8_t)r; melody_step++;
  if (ch[b].n) { remember(ch[b].ks[0], 95); remember(ch[b].ks[ch[b].n - 1], 80); }
  answer_soon(r);
}
static void release(int k) {
  int i;
  if (!dn_t[k]) return;
  touched();
  fingers--;
  if (dn_mel[k]) { int m = dn_mel[k], o = 0; dn_mel[k] = 0; for (i = 0; i < 128; i++) o |= dn_mel[i] == m; if (!o) toff(m); }
  else if (now - dn_t[k] <= LONG) { if (dn_was[k]) for (i = 0; i < 4; i++) if (ch[i].on && ch[i].key == k) { ch[i].on = 0; lit_dirty = 1; if (!lit_count()) { an.left = 0; an.n = 0; an.room = 0; } } }
  else for (i = 0; i < 4; i++) if (ch[i].on && ch[i].key == k && !an.left) answer_soon(ch[i].root);   /* after a swell it answers again */
  dn_t[k] = 0;
}
