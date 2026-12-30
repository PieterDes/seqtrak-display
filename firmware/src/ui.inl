#pragma once
#include <math.h>
#include <stdio.h>

namespace uidraw {
constexpr uint16_t rgb(int r, int g, int b) { return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3; }
static const uint16_t BG = rgb(14, 16, 20), PANEL = rgb(26, 30, 36), LINE = rgb(58, 64, 74), DIM = rgb(150, 158, 170),
                      TXT = rgb(240, 243, 247), HOT = rgb(255, 120, 40), TRACK = rgb(60, 66, 76), GREEN = rgb(80, 210, 120);
// One colour per kind of track, so a glance tells which one is active.
inline uint16_t partColor(int p) { return p < 7 ? HOT : p < 9 ? rgb(70, 190, 255) : p == 9 ? rgb(90, 220, 170) : rgb(220, 130, 255); }

struct Hash {
  uint32_t h = 2166136261u;
  void add(uint32_t v) { for (int i = 0; i < 4; i++) { h = (h ^ (v & 255)) * 16777619u; v >>= 8; } }
  void add(const char* s) { while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; add(0xFFu); }
};

template <class C> void fit(C& c, const char* s, char* out, size_t cap, int w) {   // shorten with "..." to w pixels
  snprintf(out, cap, "%s", s);
  size_t n = strlen(out);
  if (c.textWidth(out) <= w) return;
  while (n > 1) { n--; snprintf(out, cap, "%.*s...", (int)n, s); if (c.textWidth(out) <= w) return; }
}

inline float unit(const Seqtrak& s, Pid id) {      // 0 to 1; the middle if not known
  if (!s.known(id)) return 0.5f;
  int lo, hi; s.range(id, lo, hi);
  float u = (float)(s.value(id) - lo) / (hi - lo);
  return u < 0 ? 0 : u > 1 ? 1 : u;
}

template <class C> void thick(C& c, int x0, int y0, int x1, int y1, uint16_t col) {
  c.drawLine(x0, y0, x1, y1, col); c.drawLine(x0, y0 + 1, x1, y1 + 1, col);
}

// The buttons in the top row, and the editor below. x, y, width, height.
struct Box { int x, y, w, h; bool in(int px, int py, int m = 0) const { return px >= x - m && px < x + w + m && py >= y - m && py < y + h + m; } };
static const Box B_TYPE = {10, 2, 98, 21}, B_CANCEL = {10, 192, 140, 42}, B_CHANGE = {170, 192, 140, 42};
static const Box B_EDIT = {112, 2, 56, 21}, B_SAVE = {174, 2, 56, 21};
static const Box B_PREV = {192, 75, 36, 27}, B_NEXT = {232, 75, 36, 27}, B_UNDO = {273, 75, 44, 27}, B_PIC = {0, 104, 320, 38},
                 B_LESS = {4, 193, 54, 45}, B_MORE = {262, 193, 54, 45}, B_SLIDE = {74, 193, 172, 45};
inline Box opBox(const Seqtrak& s, int o) {
  if (!s.layers()) return Box{4 + o * 37, 75, 34, 27};
  return o < NLAYERS ? Box{3 + o * 28, 75, 26, 27} : Box{229, 75, 38, 27};
}
static const int TITLE_W = 108;                               // left of the drawing: opens the list of pages
inline Box typeBox(int i) { return Box{8 + i * 103, 104, 98, 62}; }
static const uint8_t TYPE_AT[3] = {1, 3, 2};                  // from left to right: drum, drum kit, synth, as on the machine
inline const char* typeName(int t) { return t == 1 ? "DRUM" : t == 2 ? "SYNTH" : t == 3 ? "DRUM KIT" : "?"; }
inline Box menuBox(int i) { return Box{4 + i % 4 * 79, 107 + i / 4 * 33, 75, 29}; }
inline Box cellBox(int k, int n) { return Box{k * 320 / n, 143, 320 / n, 48}; }

template <class C> void button(C& c, Box b, int top, const char* s, uint16_t fill, uint16_t text, uint16_t edge) {
  c.fillRoundRect(b.x, b.y - top, b.w, b.h, 4, fill); c.drawRoundRect(b.x, b.y - top, b.w, b.h, 4, edge);
  c.setTextDatum(lgfx::middle_center); c.setTextColor(text); c.drawString(s, b.x + b.w / 2, b.y - top + b.h / 2);
}

template <class C> void header(C& c, const Seqtrak& s) {
  uint16_t col = partColor(s.part());
  char b[48], t[48];
  c.fillScreen(BG);
  c.fillRect(0, 0, 5, 72, col);
  c.setTextDatum(lgfx::top_left);
  c.setFont(&lgfx::fonts::FreeSansBold9pt7b); c.setTextColor(col);
  if (s.engine(s.part()) == E_KIT || s.engine(s.part()) == E_SAMPLER) snprintf(b, sizeof b, "%s  %d", Seqtrak::partName(s.part()), s.element() + 1);
  else snprintf(b, sizeof b, "%s", Seqtrak::partName(s.part()));
  if (s.canRetype()) {                                        // the name of a drum track is a button: it changes the type
    c.drawRoundRect(B_TYPE.x, B_TYPE.y, B_TYPE.w, B_TYPE.h, 4, s.retype() != RT_NONE ? col : LINE);
    if (c.textWidth(b) < 76) c.fillTriangle(94, 10, 102, 10, 98, 15, DIM);
  }
  c.drawString(b, 14, 5);
  c.setFont(&lgfx::fonts::DejaVu12);
  if (s.canEdit()) button(c, B_EDIT, 0, s.editing() ? "DONE" : "EDIT", s.editing() ? col : PANEL, s.editing() ? BG : TXT, s.editing() ? col : LINE);
  if (s.canSave()) button(c, B_SAVE, 0, "SAVE", GREEN, BG, GREEN);
  c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
  // play state and tempo, on the right
  if (s.playing()) c.fillTriangle(236, 6, 236, 18, 247, 12, GREEN); else c.fillRect(236, 7, 11, 11, LINE);
  c.setTextDatum(lgfx::top_right); c.setTextColor(DIM);
  if (s.tempo()) { snprintf(b, sizeof b, "%d", s.tempo()); c.drawString(b, 312, 5); }
  // the sound
  c.setTextDatum(lgfx::top_left); c.setTextColor(TXT);
  const char* n = s.soundName()[0] ? s.soundName() : "...";
  c.setFont(&lgfx::fonts::FreeSansBold12pt7b);
  if (c.textWidth(n) > 298) c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
  fit(c, n, t, sizeof t, 298);
  c.setTextDatum(lgfx::middle_left);
  c.drawString(t, 14, 37);
  // the track volume
  int v = s.trackVolume();
  c.setFont(&lgfx::fonts::FreeSans9pt7b); c.setTextColor(DIM);
  if (s.muted()) {                                            // a crossed speaker in place of "Vol", and the bar goes grey
    const uint16_t RED = rgb(255, 70, 70);
    c.fillRect(14, 57, 5, 8, TXT); c.fillTriangle(17, 61, 26, 52, 26, 69, TXT);
    for (int i = -1; i < 2; i++) { c.drawLine(30 + i, 55, 41 + i, 66, RED); c.drawLine(41 + i, 55, 30 + i, 66, RED); }
    col = DIM;
  } else c.drawString("Vol", 14, 60);
  c.fillRoundRect(48, 56, 222, 9, 4, TRACK);
  if (v != NEVER) { int w = v * 222 / 127; if (w > 8) c.fillRoundRect(48, 56, w, 9, 4, col); else if (w) c.fillRect(49, 58, w, 5, col); }
  if (v != NEVER) snprintf(b, sizeof b, "%d", v); else snprintf(b, sizeof b, "--");
  c.setTextDatum(lgfx::middle_right); c.setTextColor(TXT); c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
  c.drawString(b, 312, 60);
}

template <class C> void envelope(C& c, float a, float d, int x, int w, int y, int h, uint16_t col) {
  int x1 = x + 3 + (int)(a * w * 0.42f), x2 = x1 + 6 + (int)(d * w * 0.5f), b = y + h;
  thick(c, x, b, x1, y, col);
  int px = x1, py = y;
  for (int i = 1; i <= 16; i++) {
    float t = i / 16.0f; int nx = x1 + (int)((x2 - x1) * t), ny = b - (int)(h * (1 - t) * (1 - t));
    thick(c, px, py, nx, ny, col); px = nx; py = ny;
  }
  c.fillCircle(x1, y + 1, 3, TXT);
}

// The SEQTRAK's LP-HP filter: left of the middle a low-pass, right of it a high-pass.
template <class C> void filter(C& c, int cut, float q, int x, int w, int y, int h, uint16_t col) {
  bool hp = cut > 0;
  float fc = hp ? cut / 63.0f * 0.85f : 1.05f + cut / 64.0f * 0.95f;
  int px = 0, py = 0, base = y + h / 2;
  for (int i = 0; i <= w; i += 3) {
    float f = (float)i / w, d = hp ? fc - f : f - fc, g = d > 0 ? -d * 5.0f : 0;
    if (cut) g += q * 0.95f * expf(-(f - fc) * (f - fc) * 220.0f);
    int ny = base - (int)(g * h / 2); if (ny > y + h) ny = y + h; if (ny < y) ny = y;
    if (i) thick(c, x + px, py, x + i, ny, col);
    px = i; py = ny;
  }
}

template <class C> void bar(C& c, int x, int y, int w, const char* name, float u, uint16_t col) {
  c.setTextDatum(lgfx::middle_left); c.setFont(&lgfx::fonts::FreeSans9pt7b); c.setTextColor(DIM); c.drawString(name, x, y);
  c.fillRoundRect(x + 72, y - 4, w - 72, 8, 4, TRACK);
  int f = (int)(u * (w - 72)); if (f > 8) c.fillRoundRect(x + 72, y - 4, f, 8, 4, col); else if (f > 0) c.fillRect(x + 73, y - 2, f, 4, col);
}

template <class C> void picture(C& c, const Seqtrak& s) {
  uint16_t col = partColor(s.part());
  const PageDef& d = s.pageDef();
  c.fillScreen(BG);
  c.drawFastHLine(0, 0, 320, LINE);
  c.setFont(&lgfx::fonts::FreeSans9pt7b); c.setTextColor(DIM); c.setTextDatum(lgfx::top_left);
  c.drawString(d.title, 14, 5);
  int n = s.pageCount();
  for (int i = 0; i < n; i++) {
    int x = 306 - (n - 1 - i) * 13;
    if (i == s.page()) c.fillRect(x - 4, 8, 9, 9, col); else c.drawRect(x - 4, 8, 9, 9, LINE);
  }
  const int y = 28, h = 42;
  switch (d.pid[0]) {
    case P_SOUND: {
      c.setFont(&lgfx::fonts::FreeSansBold9pt7b); c.setTextColor(TXT); c.setTextDatum(lgfx::middle_left);
      char t[40]; fit(c, s.category()[0] ? s.category() : "", t, sizeof t, 140); c.drawString(t, 14, 48);
      // where it sits between left and right
      c.drawFastHLine(180, 48, 120, LINE); c.drawFastVLine(240, 42, 13, LINE);
      c.setFont(&lgfx::fonts::FreeSans9pt7b); c.setTextColor(DIM); c.setTextDatum(lgfx::middle_center);
      c.drawString("L", 170, 48); c.drawString("R", 310, 48);
      if (s.known(P_PAN)) c.fillCircle(180 + (int)(unit(s, P_PAN) * 120), 48, 7, col);
      break;
    }
    case P_ATTACK:
      envelope(c, unit(s, P_ATTACK), unit(s, P_DECAY), 14, 136, y, h, col);
      c.drawFastVLine(160, y, h, LINE);
      filter(c, s.known(P_CUTOFF) ? s.value(P_CUTOFF) : 0, s.known(P_RESO) ? unit(s, P_RESO) : 0, 170, 136, y, h, col);
      break;
    case P_REVERB: {
      bar(c, 14, y + 10, 136, "Reverb", s.known(P_REVERB) ? unit(s, P_REVERB) : 0, col);
      bar(c, 14, y + 32, 136, "Delay", s.known(P_DELAY) ? unit(s, P_DELAY) : 0, col);
      c.drawFastVLine(160, y, h, LINE);
      int m = y + h / 2, lo = (int)((unit(s, P_EQLO) - 0.5f) * h), hi = (int)((unit(s, P_EQHI) - 0.5f) * h), px = 170, py = m - lo;
      c.drawFastHLine(170, m, 136, LINE);
      for (int i = 3; i <= 136; i += 3) {
        float f = i / 136.0f, l = 1 / (1 + expf((f - 0.3f) * 18)), r = 1 / (1 + expf((0.7f - f) * 18));
        int ny = m - (int)(lo * l + hi * r); thick(c, px, py, 170 + i, ny, col); px = 170 + i; py = ny;
      }
      break;
    }
    case P_PORTA: {
      static const int8_t UP[8] = {0, 1, 2, 3, 0, 1, 2, 3};
      int a = s.known(P_ARP) ? s.value(P_ARP) : 0;
      float gate = s.known(P_ARPGATE) ? unit(s, P_ARPGATE) : 0.5f;
      c.setTextDatum(lgfx::middle_left);
      if (!a) { c.setTextColor(DIM); c.drawString("Arpeggio off", 14, y + h / 2); break; }
      for (int i = 0; i < 8; i++) {
        int k = UP[i];
        if (a == 3 || a == 4) k = 3 - k;                          // down
        if (a == 5 || a == 6) k = (i * 5 + 2) % 4;                // random
        if (a >= 7 && a <= 10) k = i < 4 ? i : (i == 4 ? 2 : i == 5 ? 1 : i - 6);   // up and down
        if (a == 2 || a == 4 || a == 6 || a == 8 || a == 10) k = k / 2 + (i >= 4 ? 2 : 0);
        if (a >= 12 && a <= 14) { for (int j = 0; j < 3; j++) c.fillRect(14 + i * 37, y + 34 - j * 14, 5 + (int)(gate * 28), 6, col); continue; }
        c.fillRect(14 + i * 37, y + 34 - k * 11, 5 + (int)(gate * 28), 6, col);
      }
      break;
    }
    case P_ALGO: {
      static const Pid M[3] = {P_MODAMT, P_MODFREQ, P_MODFB};
      static const char* const N[3] = {"Amount", "Freq", "Feedbk"};
      for (int i = 0; i < 3; i++) bar(c, 14, y + 4 + i * 17, 292, N[i], s.known(M[i]) ? unit(s, M[i]) : 0, col);
      break;
    }
    case P_START: {
      int a = 14 + (int)((s.known(P_START) ? unit(s, P_START) : 0) * 292), b = 14 + (int)((s.known(P_END) ? unit(s, P_END) : 1) * 292);
      c.fillRect(14, y + 8, 292, 26, PANEL);
      if (b > a) c.fillRect(a, y + 8, b - a, 26, TRACK);
      if (s.known(P_LOOP) && s.value(P_LOOP) && s.known(P_LOOPLEN)) {
        int l = (int)(unit(s, P_LOOPLEN) * 292); if (a + l > b) l = b - a;
        if (l > 0) c.fillRect(a, y + 28, l, 6, col);
      }
      c.fillRect(a - 1, y + 2, 3, 38, col); c.fillRect(b - 2, y + 2, 3, 38, col);
      break;
    }
    case P_PEGAL: {
      int m = y + h / 2, x1 = 20 + (int)(unit(s, P_PEGAT) * 120), x2 = x1 + 10 + (int)(unit(s, P_PEGDT) * 130);
      int y1 = m - (int)((unit(s, P_PEGAL) - 0.5f) * h), y2 = m - (int)((unit(s, P_PEGDL) - 0.5f) * h);
      c.drawFastHLine(14, m, 292, LINE);
      thick(c, 14, m, x1, y1, col); thick(c, x1, y1, x2, y2, col); thick(c, x2, y2, 306, y2, col);
      c.fillCircle(x1, y1, 3, TXT); c.fillCircle(x2, y2, 3, TXT);
      break;
    }
  }
}

template <class C> void knobs(C& c, const Seqtrak& s, uint32_t now) {
  uint16_t col = partColor(s.part());
  const PageDef& d = s.pageDef();
  c.fillScreen(PANEL);
  c.setTextDatum(lgfx::top_center);
  for (int k = 0; k < 4; k++) {
    Pid id = (Pid)d.pid[k];
    int x = k * 80;
    bool hot = s.touched() == id && now - s.touchedAt() < 1500;
    if (hot) c.fillRect(x, 0, 80, 90, rgb(44, 50, 60));
    if (k) c.drawFastVLine(x, 10, 70, LINE);
    char b[16];
    c.setFont(&lgfx::fonts::DejaVu12); c.setTextColor(hot ? col : DIM);
    c.drawString(s.label(id), x + 40, 10);
    s.text(id, b, sizeof b);
    c.setTextColor(TXT);
    c.setFont(&lgfx::fonts::FreeSansBold18pt7b);
    if (c.textWidth(b) > 74) c.setFont(&lgfx::fonts::FreeSansBold12pt7b);
    if (c.textWidth(b) > 74) c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
    c.setTextDatum(lgfx::middle_center); c.drawString(b, x + 40, 45); c.setTextDatum(lgfx::top_center);
    if (id == P_SOUND) continue;
    // the position of the knob, from the middle for those that go both ways
    c.fillRect(x + 10, 73, 60, 5, TRACK);
    if (!s.known(id)) continue;
    int lo, hi; s.range(id, lo, hi);
    int p = (int)(unit(s, id) * 60);
    if (id == P_PORTA && s.known(P_PORTASW) && !s.value(P_PORTASW)) p = 0;
    if (lo < 0) { int m = 30; if (p < m) c.fillRect(x + 10 + p, 73, m - p, 5, col); else c.fillRect(x + 10 + m, 73, p - m, 5, col); c.fillRect(x + 10 + (p > 57 ? 57 : p), 70, 3, 11, TXT); }
    else c.fillRect(x + 10, 73, p, 5, col);
  }
}

// Drawn as one picture over the two lower bands; top is where this band starts in it.
template <class C> void keymap(C& c, const Seqtrak& s, int top) {
  uint16_t col = partColor(s.part());
  const char* const* l = s.mapLabels();
  int cur = s.categoryKey();
  c.fillScreen(BG);
  if (top == 0) {
    c.setFont(&lgfx::fonts::FreeSans9pt7b); c.setTextColor(DIM); c.setTextDatum(lgfx::top_left);
    c.drawString("Hold the sound knob, press a key", 14, 5);
  }
  c.setFont(&lgfx::fonts::Font0); c.setTextSize(1, 2); c.setTextDatum(lgfx::top_center);
  for (int k = 0; k < 16; k++) {
    int x = k % 8 * 40, y = 28 + k / 8 * 70 - top;
    bool on = k == cur;
    c.fillRoundRect(x + 1, y, 38, 66, 4, on ? col : k == 15 ? TRACK : PANEL);
    c.drawRoundRect(x + 1, y, 38, 66, 4, on ? col : LINE);
    c.setTextColor(on ? BG : DIM);
    char b[16]; snprintf(b, sizeof b, "%d", k + 1);
    c.setTextSize(1, 1); c.drawString(b, x + 20, y + 5); c.setTextSize(1, 2);
    c.setTextColor(on ? BG : TXT);
    snprintf(b, sizeof b, "%s", l[k]);
    char* second = strchr(b, '|');
    if (second) *second++ = 0;
    c.drawString(b, x + 20, y + (second ? 20 : 29));
    if (second) c.drawString(second, x + 20, y + 40);
  }
  c.setTextSize(1, 1);
}

// How the operators are connected, for each algorithm. Per operator: its place (column from the output, half rows from
// the top) and the operators it modulates, one bit each; none means that it is heard itself.
struct Node { uint8_t col, row, to; };
static const Node ALGO[12][4] = {
  {{0, 2, 0}, {1, 2, 1}, {2, 2, 2}, {3, 2, 4}}, {{0, 2, 0}, {1, 2, 1}, {2, 1, 2}, {2, 3, 2}}, {{0, 2, 0}, {1, 1, 1}, {2, 1, 2}, {1, 3, 1}},
  {{0, 2, 0}, {1, 1, 1}, {1, 3, 1}, {2, 2, 6}}, {{0, 2, 0}, {1, 0, 1}, {1, 2, 1}, {1, 4, 1}}, {{0, 1, 0}, {0, 3, 0}, {1, 3, 2}, {2, 3, 4}},
  {{0, 1, 0}, {0, 3, 0}, {1, 2, 3}, {2, 2, 4}}, {{0, 1, 0}, {1, 1, 1}, {0, 3, 0}, {1, 3, 4}}, {{0, 0, 0}, {0, 2, 0}, {0, 4, 0}, {1, 2, 7}},
  {{0, 0, 0}, {0, 2, 0}, {0, 4, 0}, {1, 3, 6}}, {{0, 0, 0}, {0, 2, 0}, {0, 4, 0}, {1, 4, 4}}, {{3, 2, 0}, {2, 2, 0}, {1, 2, 0}, {0, 2, 0}}};

template <class C> void algorithm(C& c, const Seqtrak& s, int y0, uint16_t col) {
  int a = s.opValueOf(OP_ALL, G_ALGO);
  if (a < 0 || a > 11) return;
  auto X = [](const Node& n) { return 290 - n.col * 36; };                 // the middles
  auto Y = [y0](const Node& n) { return y0 + 6 + n.row * 13 / 2; };
  for (int o = 0; o < 4; o++) for (int t = 0; t < 4; t++) if (ALGO[a][o].to >> t & 1) {
    int xa = X(ALGO[a][o]), ya = Y(ALGO[a][o]), xb = X(ALGO[a][t]), yb = Y(ALGO[a][t]), m = (xa + xb) / 2;
    c.drawFastHLine(xa, ya, m - xa + 1, DIM); c.drawFastHLine(m, yb, xb - m, DIM);
    c.drawFastVLine(m, ya < yb ? ya : yb, (ya < yb ? yb - ya : ya - yb) + 1, DIM);
  }
  c.setFont(&lgfx::fonts::Font0); c.setTextDatum(lgfx::middle_center);
  for (int o = 0; o < 4; o++) {
    int x = X(ALGO[a][o]), y = Y(ALGO[a][o]);
    bool sel = o == s.op(), off = s.opValueOf(o, S_ON) == 0, heard = !ALGO[a][o].to;
    uint16_t f = off ? BG : sel ? col : heard ? rgb(40, 96, 78) : TRACK;
    if (heard) { c.fillRect(x - 11, y - 5, 23, 12, f); c.drawRect(x - 11, y - 5, 23, 12, sel ? col : off ? LINE : f); if (a != 11) c.drawFastHLine(x + 12, y, 5, DIM); }
    else { c.fillRoundRect(x - 11, y - 5, 23, 12, 5, f); c.drawRoundRect(x - 11, y - 5, 23, 12, 5, sel ? col : off ? LINE : f); }
    char b[2] = {(char)('1' + o), 0};
    c.setTextColor(off ? DIM : sel ? BG : TXT); c.drawString(b, x + 1, y + 1);
  }
}

// Four rates and four levels: from level 4 to 1, 2 and 3, held there, and back to 4 when the key is let go.
template <class C> void rateLevel(C& c, const int* r, const int* l, int lo, int hi, int x, int w, int y, int h, uint16_t col, int cell) {
  for (int i = 0; i < 4; i++) if (r[i] == NEVER || l[i] == NEVER) return;
  auto Y = [&](int v) { return y + h - (v - lo) * h / (hi - lo); };
  int part = (w - 24) / 4, px = x, py = Y(l[3]);
  for (int i = 0; i < 4; i++) {
    if (i == 3) { thick(c, px, py, px + 24, py, col); px += 24; }
    int nx = px + 3 + (127 - r[i]) * (part - 3) / 127, ny = Y(l[i]);
    thick(c, px, py, nx, ny, i == cell ? TXT : col); px = nx; py = ny;
    c.fillCircle(px, py, i == cell ? 3 : 2, TXT);
  }
}

inline float lfoAt(int wave, float t) {                       // t in cycles; -1 to 1
  static const int8_t H[8] = {3, -6, 7, -2, 5, -7, 1, -4};
  float u = t - (int)t;
  switch (wave) {
    case 0: return sinf(u * 6.2832f);
    case 1: return u < 0.25f ? u * 4 : u < 0.75f ? 2 - u * 4 : u * 4 - 4;
    case 2: return u * 2 - 1;
    case 3: return 1 - u * 2;
    case 4: return u < 0.5f ? 1 : -1;
    case 5: return H[(int)(u * 8)] / 7.0f;
    default: return H[(int)(t * 2) * 5 % 8] / 7.0f;
  }
}

// An envelope of up to four slopes: attack, two decays, held as long as the key is down, and the release. lv[0] is where
// it starts, after a hold time if there is one. t: hold, then the slopes. sel: the slope or point to light up.
template <class C> void slopes(C& c, const int* t, const int* lv, bool hold, int hi, int x, int w, int y, int h, uint16_t col, int slope, int point) {
  for (int i = 0; i < 5; i++) if ((t[i] == NEVER && (i || hold)) || lv[i] == NEVER) return;
  auto Y = [&](int v) { return y + h - v * h / hi; };
  int part = (w - 20) / (hold ? 5 : 4), px = x, py = Y(lv[0]);
  if (hold) { int nx = px + t[0] * (part - 2) / 127; thick(c, px, py, nx, py, slope == 0 ? TXT : col); px = nx; }
  if (point == 0) c.fillCircle(px, py, 3, TXT);
  for (int i = 1; i < 5; i++) {
    if (i == 4) { thick(c, px, py, px + 20, py, col); px += 20; }
    int nx = px + 2 + t[i] * (part - 3) / 127, ny = Y(lv[i]);
    thick(c, px, py, nx, ny, slope == i ? TXT : col); px = nx; py = ny;
    c.fillCircle(px, py, point == i ? 3 : 2, TXT);
  }
}

inline float layerLfo(int wave, float t) { return lfoAt(wave == 0 ? 3 : wave == 1 ? 1 : 4, t); }
inline float soundLfo(int wave, float t) {
  static const float DUTY[5] = {0.25f, 0.333f, 0.5f, 0.667f, 0.75f};
  float u = t - (int)t;
  if (wave < 2) return wave ? lfoAt(1, t) * 0.5f + 0.5f : lfoAt(1, t);
  if (wave < 4) return lfoAt(wave, t);
  if (wave < 9) return u < DUTY[wave - 4] ? 1 : -1;
  if (wave == 9) { float v = lfoAt(1, t) * 2; return v > 1 ? 1 : v < -1 ? -1 : v; }
  return lfoAt(wave == 10 ? 5 : 6, t);
}

// Height of the filter's curve at place t, both along the same 0 to 255 scale; 0 is unchanged, in points down.
inline float filterAt(int type, float t, float cut, float res, float hp) {
  static const uint8_t SHAPE[22] = {1, 1, 1, 1, 1, 1, 2, 2, 3, 0, 3, 3, 4, 4, 1, 2, 3, 4, 0, 1, 0, 0};    // LP, HP, BP, BE
  static const uint8_t SOFT[22] = {0, 0, 1, 1, 2, 3, 0, 2, 0, 0, 1, 3, 2, 3, 2, 2, 2, 2, 0, 2, 0, 0};
  static const float SLOPE[4] = {0.8f, 0.6f, 0.4f, 0.22f};
  if (type < 0 || type > 21 || !SHAPE[type]) return 0;
  float d = t - cut, k = SLOPE[SOFT[type]], v = 0, bump = res / 127 * 11 * expf(-d * d / 160);
  switch (SHAPE[type]) {
    case 1: v = (d > 0 ? d * k : 0) - bump; break;
    case 2: v = (d < 0 ? -d * k : 0) - bump; break;
    case 3: v = fabsf(d) * (k * 0.6f + res / 400); break;
    default: v = 24 * expf(-d * d / (900 - res * 5));
  }
  if ((type == 4 || type == 5) && t < hp) v += (hp - t) * 0.4f;
  return v;
}

// Drawings for the synth layers, between the title and the right edge.
template <class C> void layerPicture(C& c, const Seqtrak& s, int y, uint16_t col) {
  const OpPage& g = s.opPageDef();
  const int x = 122, w = 176, h = 29, y0 = y + 4, ym = y0 + h / 2;
  int cell = s.opCell(), t[5], l[5];
  bool times = s.opPage() % 2 == 1;
  char b[40];
  switch (g.pic) {
    case PIC_MIX:                                             // all layers next to each other
      for (int o = 0; o < NLAYERS; o++) {
        int v = s.opValueOf(o, Y_LEVEL), on = s.opValueOf(o, Y_ON), bx = x + 4 + o * 21;
        c.drawFastHLine(bx, y0 + h + 1, 16, LINE);
        if (v == NEVER) continue;
        int n = v * h / 127;
        if (on == 1) c.fillRect(bx, y0 + h - n, 16, n, o == s.op() ? col : DIM); else c.drawRect(bx, y0 + h - n, 16, n + 1, o == s.op() ? col : LINE);
      }
      break;
    case PIC_WAVE: {
      const char* cat; const char* n = s.waveName(&cat);
      c.setTextDatum(lgfx::top_left); c.setTextColor(TXT); c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
      if (c.textWidth(n) > 186) c.setFont(&lgfx::fonts::DejaVu12);
      fit(c, n, b, sizeof b, 186); c.drawString(b, x, y0 + 1);
      c.setFont(&lgfx::fonts::DejaVu9); c.setTextColor(col); c.drawString(cat, x, y0 + 20);
      break;
    }
    case PIC_TUNE: {                                          // two octaves down to two up, and where a C now sounds
      int co = s.opValue(Y_COARSE), fi = s.opValue(Y_FINE);
      for (int i = 0; i <= 48; i++) {
        bool black = (0x54A >> i % 12) & 1;
        c.drawFastVLine(x + 4 + i * 7 / 2, y0 + (black ? 16 : i % 12 ? 12 : 4), y0 + h - (y0 + (black ? 16 : i % 12 ? 12 : 4)), i == 24 ? DIM : LINE);
      }
      if (co == NEVER || fi == NEVER) break;
      int px = x + 4 + ((co - 40) * 64 + fi - 64) * 7 / 128;
      c.fillRect(px - 1, y0, 3, h, col); c.fillCircle(px, y0 + 2, 3, TXT);
      break;
    }
    case PIC_FILT: {
      int ty = s.opValue(Y_FTYPE), cu = s.opValue(Y_CUT), re = s.opValue(Y_RES), hp = s.opValue(Y_HPF), py = 0;
      c.drawFastHLine(x, y0 + h + 1, w, LINE);
      if (ty == NEVER || cu == NEVER || re == NEVER) break;
      for (int i = 0; i <= w; i++) {
        float v = 12 + filterAt(ty, i * 255.0f / w, cu, re, hp == NEVER ? 0 : hp);
        int ny = y0 + (int)(v > h ? h : v < 0 ? 0 : v);
        if (i) thick(c, x + i - 1, py, x + i, ny, col);
        py = ny;
      }
      break;
    }
    case PIC_AEG:
      t[0] = 0; l[0] = s.opValue(Y_AL0); l[4] = 0;
      for (int i = 0; i < 4; i++) { t[i + 1] = s.opValue(Y_AT1 + i); if (i < 3) l[i + 1] = s.opValue(Y_AL1 + i); }
      c.drawFastHLine(x, y0 + h + 1, w, LINE);
      slopes(c, t, l, false, 127, x, w, y0, h, col, times ? cell + 1 : -1, times ? -1 : cell);
      break;
    case PIC_FEG: case PIC_PEGS: {
      int ti = g.pic == PIC_FEG ? Y_FT0 : Y_PT0, li = g.pic == PIC_FEG ? Y_FL0 : Y_PL0;
      for (int i = 0; i < 5; i++) { t[i] = s.opValue(ti + i); l[i] = s.opValue(li + i); }
      c.drawFastHLine(x, ym, w, LINE);
      slopes(c, t, l, true, 255, x, w, y0, h, col, times ? cell : -1, times ? -1 : cell);
      break;
    }
    case PIC_ELFO: case PIC_SLFO: {
      bool whole = g.pic == PIC_SLFO; int v = s.opValue(whole ? (int)Z_WAVE : (int)Y_LWAVE);
      c.drawFastHLine(x, ym, w, LINE);
      if (v == NEVER || (whole && v > 11)) break;
      int py = 0;
      for (int i = 0; i <= w; i++) {
        float u = i * 2.999f / w;
        int ny = ym - (int)((whole ? soundLfo(v, u) : layerLfo(v, u)) * h / 2);
        if (i) thick(c, x + i - 1, py, x + i, ny, col);
        py = ny;
      }
      break;
    }
    case PIC_EQ: {
      int ty = s.opValue(Y_EQT), q = s.opValue(Y_EQQ), f1 = s.opValue(Y_EF1), g1 = s.opValue(Y_EG1), f2 = s.opValue(Y_EF2), g2 = s.opValue(Y_EG2), py = 0;
      c.drawFastHLine(x, ym, w, LINE);
      if (ty == NEVER || q == NEVER || f1 == NEVER || g1 == NEVER || f2 == NEVER || g2 == NEVER) break;
      for (int i = 0; i <= w; i++) {
        float p = i * 255.0f / w, v = 0;                      // in the EQ's own steps, 32 = 12 dB
        if (ty == 0) v = (g1 - 64) / (1 + expf((p - f1) / 7)) + (g2 - 64) / (1 + expf((f2 - p) / 7));
        if (ty == 1) v = (g1 - 64) * expf(-(p - f1) * (p - f1) / (1500.0f / (1 + q * 0.4f)));
        if (ty > 1 && ty < 5) v = (ty - 1) * 10;
        int ny = ym - (int)(v * h / 2 / 34);
        if (i) thick(c, x + i - 1, py, x + i, ny, col);
        py = ny;
      }
      break;
    }
    case PIC_RANGE: {                                         // keys from left to right, how hard they are played upwards
      int a = s.opValue(Y_KLO), z = s.opValue(Y_KHI), v = s.opValue(Y_VLO), u = s.opValue(Y_VHI);
      c.drawRect(x, y0, w, h + 1, LINE);
      for (int i = 12; i < 128; i += 12) c.drawFastVLine(x + i * w / 128, y0, h, i == 60 ? DIM : LINE);
      if (a == NEVER || z == NEVER || v == NEVER || u == NEVER || a > z || v > u) break;
      c.fillRect(x + a * w / 128, y0 + h - u * h / 127, (z + 1) * w / 128 - a * w / 128, (u - v + 1) * h / 127 + 1, col);
      break;
    }
    default:
      c.setTextDatum(lgfx::top_left); c.setFont(&lgfx::fonts::DejaVu12); c.setTextColor(DIM);
      c.drawString("Added to every layer,", x, y0 + 1); c.drawString("0 = as each layer is set", x, y0 + 16);
  }
}

template <class C> void opPicture(C& c, const Seqtrak& s, int y, uint16_t col) {
  if (s.layers()) { layerPicture(c, s, y, col); return; }
  const OpPage& g = s.opPageDef();
  const int x = 112, w = 194, h = 30, ym = y + 4 + h / 2;
  char b[16];
  int r[4], l[4];
  switch (g.pic) {
    case PIC_ALGO: algorithm(c, s, y, col); break;
    case PIC_RATIO: {
      algorithm(c, s, y, col);
      int co = s.opValue(S_COARSE), fi = s.opValue(S_FINE);
      if (s.opValue(S_MODE) != 0 || co == NEVER || fi == NEVER) break;
      int q = (co ? co * 100 : 50) * (100 + fi) / 100;       // how many times the note's own pitch
      snprintf(b, sizeof b, "x%d.%02d", q / 100, q % 100);
      c.setFont(&lgfx::fonts::FreeSansBold9pt7b); c.setTextColor(TXT); c.setTextDatum(lgfx::middle_left); c.drawString(b, 104, ym);
      break;
    }
    case PIC_ENV:
      for (int i = 0; i < 4; i++) { r[i] = s.opValue(S_R1 + i); l[i] = s.opValue(S_L1 + i); }
      c.drawFastHLine(x, y + 4 + h + 1, w, LINE);
      rateLevel(c, r, l, 0, 127, x, w, y + 4, h, col, s.opCell()); break;
    case PIC_PEG:
      for (int i = 0; i < 4; i++) { r[i] = s.opValue(G_R1 + i); l[i] = s.opValue(G_L1 + i); }
      c.drawFastHLine(x, ym, w, LINE);
      rateLevel(c, r, l, 16, 112, x, w, y + 4, h, col, s.opCell()); break;
    case PIC_KEYS: {                                          // louder or softer away from the middle of the keyboard
      c.drawFastHLine(x, ym, w, LINE); c.drawFastVLine(x + w / 2, y + 3, h + 2, LINE);
      for (int side = 0; side < 2; side++) {
        int d = s.opValue(side ? S_KRD : S_KLD), k = s.opValue(side ? S_KRC : S_KLC), px = x + w / 2, py = ym;
        if (d == NEVER || k == NEVER) continue;
        for (int i = 1; i <= 16; i++) {
          float t = i / 16.0f, v = (k == 0 || k == 3 ? t : t * t * t) * d / 127.0f * h / 2;
          int nx = x + w / 2 + (side ? 1 : -1) * i * w / 32, ny = ym + (int)(k < 2 ? v : -v);
          thick(c, px, py, nx, ny, col); px = nx; py = ny;
        }
      }
      break;
    }
    case PIC_LFO: {
      int v = s.opValue(G_WAVE);
      if (v == NEVER) break;
      int py = ym - (int)(lfoAt(v, 0) * h / 2);
      for (int i = 1; i <= w; i++) {
        int ny = ym - (int)(lfoAt(v, i * 3.0f / (w + 1)) * h / 2);
        thick(c, x + i - 1, py, x + i, ny, col); py = ny;
      }
      break;
    }
    default: break;
  }
}

// The editor. Drawn as one picture over the two lower bands; top is where this band starts on the screen.
template <class C> void editor(C& c, const Seqtrak& s, int top) {
  uint16_t col = partColor(s.part());
  const OpPage& g = s.opPageDef();
  char b[16];
  c.fillScreen(BG);
  c.drawFastHLine(0, 72 - top, 320, LINE);
  c.setFont(&lgfx::fonts::DejaVu12);
  for (int o = 0; o <= s.opAll(); o++) {
    snprintf(b, sizeof b, o == s.opAll() ? "ALL" : s.layers() ? "%d" : "OP%d", o + 1);
    bool on = o == s.op(), off = s.layers() && o < NLAYERS && s.opValueOf(o, Y_ON) == 0;    // a silent layer is only an outline
    button(c, opBox(s, o), top, b, on ? off ? rgb(44, 50, 60) : col : off ? BG : PANEL, on && !off ? BG : off && !on ? DIM : TXT, on ? col : LINE);
  }
  if (!s.layers()) { button(c, B_PREV, top, "<", PANEL, TXT, LINE); button(c, B_NEXT, top, ">", PANEL, TXT, LINE); }
  c.setFont(&lgfx::fonts::DejaVu9);
  button(c, B_UNDO, top, "UNDO", s.canUndo() ? PANEL : BG, s.canUndo() ? TXT : LINE, LINE);
  if (s.opMenu()) {
    c.setFont(&lgfx::fonts::DejaVu9);
    for (int i = 0; i < s.opPages(); i++) { bool on = i == s.opPage(); button(c, menuBox(i), top, s.opPageAt(i).title, on ? col : PANEL, on ? BG : TXT, on ? col : LINE); }
    return;
  }
  c.setTextDatum(lgfx::top_left); c.setFont(&lgfx::fonts::DejaVu12); c.setTextColor(TXT);
  int ty = B_PIC.y - top;
  c.drawString(g.title, 8, ty + 5);
  for (int i = 0; i < 3; i++) c.fillRect(8, ty + 24 + i * 4, 13, 2, DIM);       // the sign for "more pages here"
  snprintf(b, sizeof b, "%d / %d", s.opPage() + 1, s.opPages());
  c.setFont(&lgfx::fonts::DejaVu9); c.setTextColor(DIM); c.drawString(b, 27, ty + 25);
  if (s.layers()) { c.fillTriangle(114, ty + 13, 114, ty + 25, 108, ty + 19, DIM); c.fillTriangle(308, ty + 13, 308, ty + 25, 314, ty + 19, DIM); }
  opPicture(c, s, ty, col);
  for (int k = 0; k < g.n; k++) {
    int i = g.set[k]; Box q = cellBox(k, g.n); int y = q.y - top, m = q.x + q.w / 2;
    bool on = k == s.opCell();
    c.fillRect(q.x, y, q.w, q.h, on ? rgb(44, 50, 60) : PANEL);
    if (on) c.fillRect(q.x, y, q.w, 2, col);
    if (k) c.drawFastVLine(q.x, y + 6, q.h - 12, LINE);
    c.setFont(&lgfx::fonts::DejaVu12); if (c.textWidth(s.opDef(i).label) > q.w - 4) c.setFont(&lgfx::fonts::DejaVu9);
    c.setTextColor(on ? col : DIM); c.setTextDatum(lgfx::top_center);
    c.drawString(s.opDef(i).label, m, y + 5);
    s.opText(i, b, sizeof b);
    c.setFont(&lgfx::fonts::FreeSansBold12pt7b); if (c.textWidth(b) > q.w - 6) c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
    if (c.textWidth(b) > q.w - 4) c.setFont(&lgfx::fonts::DejaVu12);
    c.setTextColor(TXT); c.setTextDatum(lgfx::middle_center);
    c.drawString(b, m, y + 30);
    int st = s.opState(i);                       // what the machine made of the last change
    if (st != Seqtrak::O_READ) c.fillRect(m - 12, y + 43, 24, 3, st == Seqtrak::O_CONFIRMED ? GREEN : st == Seqtrak::O_REFUSED ? rgb(235, 60, 60) : LINE);
  }
  const OpDef& d = s.opDef(s.opSel());
  int v = s.opValue(s.opSel()), y = B_SLIDE.y + B_SLIDE.h / 2 - top;
  c.setFont(&lgfx::fonts::FreeSansBold18pt7b);
  button(c, B_LESS, top, "-", PANEL, TXT, LINE); button(c, B_MORE, top, "+", PANEL, TXT, LINE);
  c.fillRoundRect(B_SLIDE.x - 6, y - 7, B_SLIDE.w + 12, 14, 7, TRACK);
  if (v == NEVER) return;
  v = v < d.lo ? d.lo : v > d.hi ? d.hi : v;
  int x = B_SLIDE.x + (v - d.lo) * B_SLIDE.w / (d.hi - d.lo), x0 = d.zero ? B_SLIDE.x + (d.zero - d.lo) * B_SLIDE.w / (d.hi - d.lo) : B_SLIDE.x;
  c.fillRect(x < x0 ? x : x0, y - 4, x < x0 ? x0 - x : x - x0, 8, col);
  c.fillRoundRect(x - 7, y - 19, 14, 38, 5, TXT);
}

template <class C> void note(C& c, const Seqtrak& s) {        // in place of the lowest band
  c.fillScreen(PANEL);
  SaveState v = s.saving();
  uint16_t col = v == SV_OK ? GREEN : v == SV_FAIL || v == SV_STOP ? HOT : LINE;
  c.fillRect(0, 0, 320, 3, col);
  c.setTextDatum(lgfx::middle_center); c.setTextColor(TXT); c.setFont(&lgfx::fonts::FreeSansBold12pt7b);
  c.drawString(v == SV_OK ? "Sound saved" : v == SV_FAIL ? "Not saved" : v == SV_STOP ? "Stop playing first" : "Saving...", 160, 24);
  c.setFont(&lgfx::fonts::DejaVu12); c.setTextColor(DIM);
  if (v == SV_OK) c.drawString("Look for it under FAVORITE (key 16)", 160, 52);
  if (v == SV_STOP) c.drawString("Then tap SAVE again", 160, 52);
  if (v == SV_FAIL) {
    c.drawString(s.saveNote(), 160, 50);
    c.drawString("By hand: hold ALL, press sound knob 1", 160, 72);
  }
}

// Another type for a drum track. Drawn as one picture over the two lower bands; top is where this band starts on the screen.
template <class C> void typePanel(C& c, const Seqtrak& s, int top) {
  uint16_t col = partColor(s.part());
  const uint16_t RED = rgb(235, 60, 60);
  Retype r = s.retype();
  char b[48];
  const char* n = Seqtrak::partName(s.part());
  auto line = [&](const char* t, int y, uint16_t ink) { c.setTextColor(ink); c.setTextDatum(lgfx::middle_center); c.drawString(t, 160, y - top); };
  c.fillScreen(BG);
  c.drawFastHLine(0, 72 - top, 320, LINE);
  c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
  if (r == RT_PICK) {
    snprintf(b, sizeof b, "%s is a", n); line(b, 88, TXT);
    for (int i = 0; i < 3; i++) {
      bool on = TYPE_AT[i] == s.trackType();
      c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
      button(c, typeBox(i), top, typeName(TYPE_AT[i]), on ? col : PANEL, on ? BG : TXT, on ? col : LINE);
    }
    c.setFont(&lgfx::fonts::DejaVu12);
    line("Tap another type to change the track", 180, DIM);
    button(c, B_CANCEL, top, "CANCEL", PANEL, TXT, LINE);
    return;
  }
  if (r == RT_ASK || r == RT_STOP) {
    snprintf(b, sizeof b, "Change %s to %s?", n, typeName(s.retypeTo())); line(b, 90, TXT);
    c.setFont(&lgfx::fonts::DejaVu12);
    if (r == RT_STOP) { line("The SEQTRAK is playing.", 122, HOT); line("Stop it, then tap CHANGE again.", 142, HOT); }
    else {
      line("This erases the patterns on this track", 116, HOT); line("and replaces its sound.", 134, HOT);
      line("UNDO cannot bring them back.", 160, TXT);
    }
    button(c, B_CANCEL, top, "CANCEL", PANEL, TXT, LINE); button(c, B_CHANGE, top, "CHANGE", RED, TXT, RED);
    return;
  }
  c.setFont(&lgfx::fonts::FreeSansBold12pt7b);
  if (r == RT_WAIT) line("Changing...", 130, TXT);
  if (r == RT_OK) { snprintf(b, sizeof b, "%s is now a %s", n, typeName(s.trackType())); c.setFont(&lgfx::fonts::FreeSansBold9pt7b); line(b, 130, GREEN); }
  if (r == RT_FAIL) {
    line("Not changed", 110, HOT);
    c.setFont(&lgfx::fonts::DejaVu12); line(s.retypeNote(), 140, TXT);
    button(c, B_CANCEL, top, "CLOSE", PANEL, TXT, LINE);
  }
}

template <class C> void waiting(C& c, Link link, uint32_t now, int band) {
  static const char* const HEAD[] = {"Looking for the SEQTRAK", "Connecting", "Connected, waiting for an answer"};
  c.fillScreen(BG);
  c.setTextDatum(lgfx::middle_center); c.setTextColor(TXT);
  if (band == 0) { c.setFont(&lgfx::fonts::FreeSansBold9pt7b); c.drawString(HEAD[link < 3 ? link : 0], 160, 52); }
  if (band == 1) {
    int n = now / 400 % 3;
    for (int i = 0; i < 3; i++) c.fillCircle(136 + i * 24, 14, 5, i == n ? HOT : LINE);
    if (link == L_SEARCH) { c.setFont(&lgfx::fonts::FreeSansBold12pt7b); c.setTextColor(HOT); c.drawString("Hold ALL, press SWING", 160, 58); }
  }
  if (band == 2 && link == L_SEARCH) {
    c.setFont(&lgfx::fonts::FreeSans9pt7b); c.setTextColor(DIM);
    c.drawString("on the SEQTRAK, each time you", 160, 14); c.drawString("switch it on. Close the phone app.", 160, 36);
  }
}
}  // namespace uidraw

template <class Canvas, class Push>
void Ui::draw(const Seqtrak& s, Link link, uint32_t now, bool force, Canvas& c, Push push) {
  using namespace uidraw;
  static const int Y[BANDS] = {0, 72, 150};
  Hash h[BANDS];
  bool ready = link == L_READY && s.answers();
  for (int b = 0; b < BANDS; b++) h[b].add(ready ? 100u : link);
  bool type = ready && s.retype() != RT_NONE, map = ready && s.mapShown() && !type, edit = ready && s.editing() && !map && !type, notice = ready && s.saving() != SV_NONE;
  if (!ready) h[1].add(now / 400 % 3);
  else {
    const PageDef& d = s.pageDef();
    for (int b = 0; b < BANDS; b++) { h[b].add(s.part()); h[b].add(s.engine(s.part())); }
    h[0].add(s.soundName()); h[0].add(s.trackVolume()); h[0].add(s.playing()); h[0].add(s.tempo()); h[0].add(s.element());
    h[0].add(s.canEdit() ? s.editing() ? 2 : 1 : 0); h[0].add(s.canSave()); h[0].add(s.canRetype()); h[0].add(s.muted()); h[0].add(type);
    for (int b = 1; b < BANDS; b++) { h[b].add(s.page()); for (int k = 0; k < 4; k++) h[b].add(s.value((Pid)d.pid[k])); }
    if (type) for (int b = 1; b < BANDS; b++) { h[b] = Hash(); h[b].add("type"); h[b].add(s.part()); h[b].add(s.retype()); h[b].add(s.trackType()); h[b].add(s.retypeTo()); h[b].add(s.retypeNote()); }
    else if (map) for (int b = 1; b < BANDS; b++) { h[b] = Hash(); h[b].add("map"); h[b].add(s.engine(s.part())); h[b].add(s.part()); h[b].add(s.categoryKey()); }
    else if (edit) for (int b = 1; b < BANDS; b++) {
      h[b] = Hash(); h[b].add("edit"); h[b].add(s.op()); h[b].add(s.opPage()); h[b].add(s.opCell()); h[b].add(s.canUndo()); h[b].add(s.opMenu());
      const OpPage& g = s.opPageDef();
      for (int k = 0; k < g.n; k++) { h[b].add(s.opValue(g.set[k])); h[b].add(s.opState(g.set[k])); }
      if (b > 1) continue;                                    // the drawing shows more than this page's values
      for (int i = 0; i < s.opDefs(); i++) h[b].add(s.opValue(i));
      if (!s.layers()) h[b].add(s.opValueOf(OP_ALL, G_ALGO));
      for (int o = 0; o < s.opAll(); o++) { h[b].add(s.opValueOf(o, 0)); h[b].add(s.opValueOf(o, 1)); }   // on or off, and the level
    }
    else {
    h[1].add(s.category()); h[2].add(s.value(P_PORTASW));
    char t[16]; s.text(P_SOUND, t, sizeof t); h[2].add(t);
    h[2].add(now - s.touchedAt() < 1500 ? s.touched() : -1);
    }
  }
  if (notice) { h[2] = Hash(); h[2].add("note"); h[2].add(s.saving()); h[2].add(s.saveNote()); }
  for (int b = 0; b < BANDS; b++) {
    if (!force && h[b].h == sig_[b]) continue;
    sig_[b] = h[b].h;
    if (!ready) waiting(c, link, now, b);
    else if (b == 0) header(c, s);
    else if (b == 2 && notice) note(c, s);
    else if (type) typePanel(c, s, Y[b]);
    else if (edit) editor(c, s, Y[b]);
    else if (map) keymap(c, s, Y[b] - Y[1]);
    else if (b == 1) picture(c, s);
    else knobs(c, s, now);
    push(b, Y[b], (b + 1 < BANDS ? Y[b + 1] : H) - Y[b]);
  }
}

inline void Ui::touch(Seqtrak& s, bool down, int x, int y, uint32_t now) {
  using namespace uidraw;
  bool first = down && !down_;
  down_ = down;
  if (!down) { slide_ = false; step_ = 0; return; }
  if (s.retype() != RT_NONE) {
    if (!first || s.retype() == RT_WAIT) return;
    if (s.retype() == RT_PICK) for (int i = 0; i < 3; i++) if (typeBox(i).in(x, y, 2)) { s.pickType(TYPE_AT[i]); return; }
    if ((s.retype() == RT_ASK || s.retype() == RT_STOP) && B_CHANGE.in(x, y)) { s.confirmType(); return; }
    if (y <= 72 || s.retype() >= RT_OK || B_CANCEL.in(x, y, 4)) s.closeRetype();
    return;
  }
  if (first) {
    if (s.canRetype() && !s.mapShown() && s.saving() == SV_NONE && B_TYPE.in(x, y, 4)) { s.openRetype(); return; }
    if (s.canEdit() && B_EDIT.in(x, y, 5)) { s.toggleEdit(); return; }
    if (s.canSave() && B_SAVE.in(x, y, 5)) { s.save(); return; }
    if (s.saving() != SV_NONE && y >= 150) { if (s.saving() >= SV_OK) s.closeNote(); return; }
    if (y <= 72 || s.mapShown()) { s.toggleMap(); return; }
    if (!s.editing()) { s.turnPage(x < W / 2 ? -1 : 1); return; }
  }
  if (s.editing() && !s.mapShown() && s.saving() == SV_NONE) editTouch(s, first, x, y, now);
}

inline void Ui::editTouch(Seqtrak& s, bool first, int x, int y, uint32_t now) {
  using namespace uidraw;
  int i = s.opSel(), v = s.opValue(i);
  const OpDef& d = s.opDef(i);
  if (first) {
    for (int o = 0; o <= s.opAll(); o++) if (opBox(s, o).in(x, y, 1)) { s.chooseOp(o); return; }
    if (!s.layers() && B_PREV.in(x, y, 1)) { s.turnOpPage(-1); return; }
    if (!s.layers() && B_NEXT.in(x, y, 1)) { s.turnOpPage(1); return; }
    if (B_UNDO.in(x, y, 1)) { s.undo(); return; }
    if (s.opMenu()) {
      for (int k = 0; k < s.opPages(); k++) if (menuBox(k).in(x, y, 2)) { s.openOpPage(k); return; }
      return;
    }
    if (B_PIC.in(x, y)) { if (x < TITLE_W) s.toggleOpMenu(); else s.turnOpPage(x < 211 ? -1 : 1); return; }
    int n = s.opPageDef().n;
    for (int k = 0; k < n; k++) if (cellBox(k, n).in(x, y)) { s.chooseOpCell(k); return; }
    if (v == NEVER) return;
    if (B_LESS.in(x, y, 2)) step_ = -1; else if (B_MORE.in(x, y, 2)) step_ = 1;
    if (step_) { s.setOp(i, v + step_); steps_ = 0; repeat_ = now + 450; return; }
    if (B_SLIDE.in(x, y, 14)) { slide_ = true; lastX_ = x; }
    return;
  }
  if (v == NEVER || s.opMenu()) return;
  if (step_ && (int32_t)(now - repeat_) >= 0) {   // held: quicker after a while on a long list
    s.setOp(i, v + step_ * (d.hi - d.lo > 1000 && ++steps_ > 20 ? 5 : 1)); repeat_ = now + 90;
  }
  if (!slide_) return;
  // The panel gives a wild last reading as the finger lifts, so each position only counts once the next one follows.
  int px = lastX_; lastX_ = x;
  int t = (px - B_SLIDE.x) * 2 * (d.hi - d.lo) + B_SLIDE.w;
  s.setOp(i, t < 0 ? d.lo : d.lo + t / (2 * B_SLIDE.w));
}
