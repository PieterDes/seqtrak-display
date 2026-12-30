// Runs the display's own code against a simulated SEQTRAK, over real BLE-MIDI packets of 20 bytes.
#include "../src/seqtrak.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "../src/ui.h"
#include <map>
#include <vector>
#include <string>
#include <deque>
#include <cstdio>
static int bad = 0;
#define CHECK(c) do { if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
#define EQ(a, b) do { std::string x_ = (a), y_ = (b); if (x_ != y_) { bad++; printf("FAIL line %d: '%s' instead of '%s'\n", __LINE__, x_.c_str(), y_.c_str()); } } while (0)
typedef std::vector<uint8_t> V;
#define AD(h, m, l) ((h) << 16 | (m) << 8 | (l))

struct Fake {
  std::map<uint32_t, V> mem; std::deque<std::pair<uint32_t, V>> air; BleMidiDecoder dec; Seqtrak s; uint32_t t = 1000;
  int asked = 0, writes = 0; bool txsx = true; int drop = 0; bool stampAll = false;
  void name(int p, const char* n) { V v; for (int i = 0; i < 5; i++) { v.push_back(0); for (int k = 0; k < 7; k++) { size_t j = i * 7 + k; v.push_back(j < strlen(n) ? n[j] : 0); } } mem[AD(1, 0x10 | p, 0x35)] = v; }
  void smp(int e, const char* n) { for (int c = 0; c < 21; c++) mem[AD(0x50, e << 4 | 10, c / 7 * 8 + 1 + c % 7)] = V{(uint8_t)(c < (int)strlen(n) ? n[c] : 0)}; }
  Fake() {
    mem[AD(0x30, 0x40, 0x76)] = {0, 123}; mem[AD(1, 0x10, 0x27)] = {7}; mem[AD(1, 0x10, 0x20)] = {0}; mem[AD(1, 0x10, 0x15)] = {0};
    mem[AD(0, 0, 0x13)] = {0x70}; mem[AD(0, 0, 0x14)] = {1}; mem[AD(0x30, 0x40, 0x63)] = {0}; mem[AD(1, 0x10, 0x28)] = {0};
    for (int p = 0; p < 11; p++) {
      mem[AD(1, 0x10 | p, 0x3C)] = {(uint8_t)(p < 7 ? 1 : p < 9 ? 2 : p == 9 ? 4 : 5)}; mem[AD(1, 0x10 | p, 0x30)] = {0}; mem[AD(1, 0x10 | p, 0x3D)] = {0};
      mem[AD(0x30, 0x50 | p, 0)] = {(uint8_t)(80 + p)}; mem[AD(0x30, 0x50 | p, 1)] = {64}; mem[AD(0x30, 0x50 | p, 0x29)] = {0};
      for (int l : {0, 1, 2, 3, 4, 5, 0x1C, 0x23, 0x2C, 0x2D, 0x1F, 0x48, 0x4D}) mem[AD(0x31, 0x10 | p, l)] = {64};
      mem[AD(0x31, 0x10 | p, 0x23)] = {1}; mem[AD(0x31, 0x10 | p, 0x1E)] = {0}; mem[AD(0x31, 0x10 | p, 0x19)] = {40}; mem[AD(0x31, 0x10 | p, 0x1A)] = {12};
      mem[AD(0x31, 0x30 | p, 3)] = {2, 0}; mem[AD(0x31, 0x30 | p, 5)] = {0, 16};
      mem[AD(0x31, 0x50 | p, 0)] = {0}; mem[AD(0x31, 0x50 | p, 8)] = {3}; mem[AD(0x31, 0x50 | p, 0x14)] = {0, 100};
      name(p, p == 9 ? "FM Digital Brass" : p < 7 ? "Tight Punchy Kick 2" : "InsideTheWormhole");
      for (int e = 0; e < 7; e++) {
        int m = e << 4 | p;
        mem[AD(0x41, m, 0x4F)] = {(uint8_t)(64 + e)}; mem[AD(0x41, m, 0x0B)] = {64}; mem[AD(0x41, m, 0x2E)] = {(uint8_t)(100 + e)}; mem[AD(0x41, m, 0x33)] = {5}; mem[AD(0x41, m, 0x35)] = {70}; mem[AD(0x41, m, 0x37)] = {20}; mem[AD(0x41, m, 8)] = {0};
        mem[AD(0x42, m, 0x36)] = {64}; mem[AD(0x42, m, 0x39)] = {96}; mem[AD(0x41, m, 0x58)] = {40}; mem[AD(0x41, m, 0x59)] = {64}; mem[AD(0x41, m, 0x5E)] = {1, 50}; mem[AD(0x41, m, 0x60)] = {0, 100};
      }
    }
    mem[AD(0x48, 9, 0)] = {4};
    for (int o = 0; o < 4; o++) { int m = o << 4 | 9; mem[AD(0x49, m, 0x13)] = {(uint8_t)(100 - o * 20)}; mem[AD(0x49, m, 0x14)] = {(uint8_t)(o * 9)}; mem[AD(0x49, m, 0x12)] = {30}; mem[AD(0x49, m, 0)] = {1};
      mem[AD(0x49, m, 0x19)] = {0}; mem[AD(0x49, m, 0x1A)] = {(uint8_t)(o + 1)}; mem[AD(0x49, m, 0x1B)] = {0}; mem[AD(0x49, m, 0x1C)] = {64};
      static const uint8_t E[8] = {110, 80, 60, 70, 127, 90, 60, 0}; for (int i = 0; i < 8; i++) mem[AD(0x49, m, 2 + i)] = {(uint8_t)(E[i] - (i < 7 ? o * 12 : 0))};
      mem[AD(0x49, m, 0x0A)] = {10}; mem[AD(0x49, m, 0x0C)] = {40}; mem[AD(0x49, m, 0x0D)] = {90}; mem[AD(0x49, m, 0x0E)] = {0}; mem[AD(0x49, m, 0x0F)] = {2};
      mem[AD(0x49, m, 0x11)] = {5}; mem[AD(0x49, m, 0x15)] = {0}; mem[AD(0x49, m, 0x17)] = {1}; mem[AD(0x49, m, 0x18)] = {1}; }
    mem[AD(0x48, 9, 2)] = {66}; mem[AD(0x48, 9, 4)] = {0}; mem[AD(0x48, 9, 5)] = {64}; mem[AD(0x48, 9, 6)] = {0}; mem[AD(0x48, 9, 7)] = {12};
    for (int i = 0; i < 4; i++) { mem[AD(0x48, 9, 0x0A + i)] = {(uint8_t)(100 - i * 20)}; mem[AD(0x48, 9, 0x0E + i)] = {(uint8_t)(i == 0 ? 90 : i == 1 ? 50 : 64)}; }
    for (int e = 0; e < 7; e++) { int m = e << 4 | 10; uint32_t x = 94239; V n{(uint8_t)(x >> 21), (uint8_t)(x >> 14 & 127), (uint8_t)(x >> 7 & 127), (uint8_t)(x & 127)};
      mem[AD(0x50, m, 0x6A)] = n; mem[AD(0x50, m, 0x66)] = {0, 0, 100, 0}; mem[AD(0x50, m, 0x60)] = {0, 1, 30, 0}; mem[AD(0x50, m, 0x5F)] = {1}; smp(e, e == 0 ? "Singing - Female - Ah 1" : "Riser - Noise 1"); }
    mem[AD(1, 0x10, 0x18)] = {0};
    s.begin(tx, this);
  }
  // a synth sound: every layer setting, with 2-byte fields at their first address
  void synth(int p, int on = 3, int seed = 0) {
    for (int e = 0; e < 8; e++) {
      int m = e << 4 | p; auto a = [&](int l, int v) { mem[AD(0x41, m, l)] = {(uint8_t)v}; }; auto a2 = [&](int l, int v) { mem[AD(0x41, m, l)] = {(uint8_t)(v >> 7), (uint8_t)(v & 127)}; };
      auto f = [&](int l, int v) { mem[AD(0x42, m, l)] = {(uint8_t)v}; }; auto f2 = [&](int l, int v) { mem[AD(0x42, m, l)] = {(uint8_t)(v >> 7), (uint8_t)(v & 127)}; };
      a(0, e < on); a(1, e == 2); a2(3, e ? 545 + e * 100 + seed : 1034); a(8, 0); a(0x0B, 64 + (e & 1 ? 20 : -20)); a(0x0C, 0); a(0x0F, 0); a(0x10, 0); a(0x11, e ? 127 : 59); a(0x12, 1); a(0x13, e ? 127 : 100); a(0x15, 0);
      a(0x26, 0); a2(0x27, 300); a(0x2E, 110 - e * 12); a(0x2F, 90); a(0x33, 20 + e * 10); a(0x34, 64); a(0x35, 100); a(0x37, 50); a(0x38, 0); a(0x39, 127); a(0x3A, 100); a(0x3B, 60);
      a(0x4F, e == 1 ? 76 : 64); a(0x50, 64 + e); a(0x51, 64); a(0x53, 0); a(0x54, 96); for (int i = 0; i < 5; i++) { a(0x57 + i, i * 25); a2(0x5C + i * 2, 128 + (i - 2) * 50); f(0x0E + i, 20 + i * 20); f2(0x13 + i * 2, i == 1 ? 255 : i == 2 ? 180 : 128); } a(0x66, 64);
      f(0, e == 1 ? 8 : 0); f2(1, 190 - e * 20); f(3, 70); f(5, 60); f2(7, 40); f2(0x0C, 230); f(0x1D, 90); f(0x30, 74); f(0x32, 0); f(0x33, 7); f2(0x34, 54); f(0x36, 80); f2(0x37, 231); f(0x39, 50);
      f(0x3A, e % 3); f(0x3B, 1); f(0x3C, 0); f(0x3D, 38); f(0x3E, 0); f(0x3F, 10); f(0x40, 0); f(0x41, 0);
    }
    auto w = [&](int l, int v) { mem[AD(0x31, 0x40 | p, l)] = {(uint8_t)v}; }; w(1, 0); w(2, 32); w(3, 11); w(4, 0); w(5, 0); w(6, 0); w(9, 2); w(0x0B, 64); w(0x0C, 0); w(0x0E, 12); w(0x0F, 3); w(0x11, 66); w(0x12, 0);
    for (int l = 0x2E; l < 0x35; l++) mem[AD(0x31, 0x10 | p, l)] = {64};
  }
  static bool tx(const uint8_t* d, size_t n, void* c) {
    Fake* f = (Fake*)c; uint8_t b[20]; size_t l = bleMidiEncodeSysex(d, n, f->t, b, 20); CHECK(l > 0 && l <= 20);
    struct S : MidiSink { V v; void onMidi(uint8_t, uint8_t, uint8_t) override { bad++; } void onSysex(const uint8_t* d, size_t n) override { v.assign(d, d + n); } } k;
    BleMidiDecoder dd; dd.packet(b, l, k); CHECK(k.v == V(d, d + n));
    uint32_t a = AD(d[6], d[7], d[8]);
    if ((d[2] & 0xF0) == 0x10) { f->writes++;
      if (a == AD(1, 0x32, 1)) {                       // save the sound: as seqtrak-studio expects it to answer
        f->saves++; int p = d[9];
        if (f->saveMode == 1) { f->name(p, "FM Digital Bra_edit01"); f->sx(AD(1, 0x32, 3), {0, 0, 0, (uint8_t)p, 32, 5}, 300); }
        if (f->saveMode == 2) f->sx(AD(1, 0x32, 3), {(uint8_t)p, 3}, 300);
        if (f->saveMode == 3) { f->cc(p, 0, 63); f->cc(p, 32, 32); f->msg({(uint8_t)(0xC0 | p), 5}); }
        return true;
      }
      if (a == AD(1, 0x33, 0)) {                       // another type for a track
        f->retypes++; CHECK(n == 12); int p = d[9], ty = d[10]; CHECK(p < 7 && ty >= 1 && ty <= 3);
        if (f->retypeMode == 0 || f->retypeMode == 3) { f->mem[AD(1, 0x10 | p, 0x3C)] = {(uint8_t)ty}; f->name(p, ty == 2 ? "Init Synth" : ty == 3 ? "Basic Kit" : "Tight Punchy Kick 1"); if (ty == 2) f->synth(p, 1); }
        if (f->retypeMode == 0) f->sx(AD(1, 0x33, 1), {(uint8_t)p, 0}, 900);
        if (f->retypeMode == 2) f->sx(AD(1, 0x33, 1), {(uint8_t)p, 4}, 200);
        return true;
      }
      bool ed = (a >> 16) == 0x49 || (a >> 16) == 0x41 || (a >> 16) == 0x42;
      if (ed && f->deaf) return true;
      if (ed && f->loseNext) { f->loseNext--; return true; }
      CHECK(f->mem.count(a) && f->mem[a].size() == n - 10);                  // only places that exist, in their own length
      f->mem[a] = V(d + 9, d + n - 1); if (a == AD(0, 0, 0x14)) f->txsx = d[9]; return true; }
    f->asked++;
    if (!f->txsx || !f->mem.count(a) || (f->drop && rand() % f->drop == 0)) return true;
    f->due.push_back({f->t + 35, a}); return true;   // it answers with the value of that moment
  }
  int retypes = 0, retypeMode = 0;                    // 0 as it should; 1 no answer, nothing happens; 2 refuses; 3 does it, the answer is lost
  int saves = 0, saveMode = 0, loseNext = 0; bool deaf = false;
  std::vector<std::pair<uint32_t, uint32_t>> due;
  void sx(uint32_t a, V d, uint32_t delay = 5) { V m{0xF0, 0x43, 0x10, 0x7F, 0x1C, 0x0C, (uint8_t)(a >> 16), (uint8_t)(a >> 8 & 127), (uint8_t)(a & 127)}; m.insert(m.end(), d.begin(), d.end()); m.push_back(0xF7); msg(m, delay); }
  void msg(const V& m, uint32_t delay = 5) {          // into packets of at most 20 bytes, as the SEQTRAK does
    uint8_t hi = 0x80 | (t >> 7 & 63), lo = 0x80 | (t & 127); V p{hi, lo};
    for (size_t i = 0; i < m.size(); i++) {
      if (i && m[i] == 0xF7) { if (p.size() > 18) { air.push_back({t + delay, p}); p = V{hi}; } p.push_back(lo); }
      else if (p.size() == 20) { air.push_back({t + delay, p}); p = V{hi}; if (stampAll) p.push_back(lo); }
      else if (stampAll && i % 3 == 0 && i && p.size() < 19) p.push_back(lo);
      p.push_back(m[i]);
    }
    air.push_back({t + delay, p});
  }
  void cc(int ch, int n, int v) { msg({(uint8_t)(0xB0 | ch), (uint8_t)n, (uint8_t)v}); }
  void run(int ms) { while (ms-- > 0) { t++; s.run(t); while (due.size() && due[0].first <= t) { uint32_t a = due[0].second; due.erase(due.begin()); if (mem.count(a)) sx(a, mem[a]); } for (size_t i = 0; i < air.size();) if (air[i].first <= t) { V p = air[i].second; air.erase(air.begin() + i); dec.packet(p.data(), p.size(), s); } else i++; } }
  void sel(int p) { mem[AD(1, 0x10, 0x27)] = {(uint8_t)p}; sx(AD(1, 0x10, 0x27), {(uint8_t)p}); }
  std::string txt(Pid i) { char b[24]; s.text(i, b, sizeof b); return b; }
};

static LGFX_Sprite spr;
static Ui ui;
static void shot(Fake& f, const char* name, Link l = L_READY) {
  static LGFX_Sprite full; static bool init = false;
  if (!init) { full.setColorDepth(16); full.createSprite(320, 240); spr.setColorDepth(16); spr.createSprite(320, Ui::BAND_H); init = true; }
  ui.draw(f.s, l, f.t, true, spr, [&](int, int y, int h) { full.setClipRect(0, y, 320, h); spr.pushSprite(&full, 0, y); full.clearClipRect(); });
  size_t n; void* p = full.createPng(&n, 0, 0, 320, 240);
  std::string fn = std::string("/tmp/shots/") + name + ".png"; FILE* o = fopen(fn.c_str(), "wb"); fwrite(p, 1, n, o); fclose(o); free(p);
}

static void decoderTests() {
  struct S : MidiSink { std::vector<V> v; void onMidi(uint8_t a, uint8_t b, uint8_t c) override { v.push_back({a, b, c}); } void onSysex(const uint8_t* d, size_t n) override { v.push_back(V(d, d + n)); } } k;
  BleMidiDecoder d;
  auto P = [&](V p) { d.packet(p.data(), p.size(), k); };
  // packets captured from a real SEQTRAK (seqtrak-docs, 2026-10-22)
  P({0xB1, 0x89, 0xF0, 0x43, 0x10, 0x7F, 0x1C, 0x0C, 0x30, 0x40, 0x76, 0x00, 0x7B, 0x89, 0xF7});
  CHECK(k.v.size() == 1 && k.v[0] == (V{0xF0, 0x43, 0x10, 0x7F, 0x1C, 0x0C, 0x30, 0x40, 0x76, 0x00, 0x7B, 0xF7})); k.v.clear();
  P({0xB0, 0x9C, 0xB2, 0x00, 0x3F, 0x9C, 0xB2, 0x20, 0x01}); CHECK(k.v.size() == 2 && k.v[1] == (V{0xB2, 32, 1})); k.v.clear();
  P({0xB1, 0x94, 0xC2, 0x7B, 0x94, 0xF8}); CHECK(k.v.size() == 2 && k.v[0] == (V{0xC2, 0x7B, 0}) && k.v[1][0] == 0xF8); k.v.clear();
  P({0x88, 0x8A, 0xF8, 0xF7, 0xF8}); CHECK(k.v.size() == 2); k.v.clear();                                    // a timestamp that looks like F7
  P({0x80, 0x81, 0xB0, 7, 1, 7, 2, 0x82, 10, 3}); CHECK(k.v.size() == 3 && k.v[2] == (V{0xB0, 10, 3})); k.v.clear();   // running status
  P({0x80, 0x81, 0xF0, 1, 2}); P({0x80, 3, 0x85, 0xF8, 4}); P({0x80, 0x85, 0xF7}); CHECK(k.v.size() == 2 && k.v[1] == (V{0xF0, 1, 2, 3, 4, 0xF7})); k.v.clear();
  srand(1); for (int i = 0; i < 300000; i++) { V p(rand() % 21); for (auto& b : p) b = rand(); if (!p.empty()) p[0] |= 0x80; P(p); }   // must not crash or hang
}

int main() {
  decoderTests();
  { Fake f; shot(f, "0-search", L_SEARCH);
    f.s.connected(f.t); f.run(3000);
    CHECK(f.s.answers()); CHECK(f.writes == 0); CHECK(f.s.part() == 7); CHECK(f.s.tempo() == 123);
    EQ(f.s.soundName(), "InsideTheWormhole"); EQ(f.s.category(), "SFX"); CHECK(f.s.trackVolume() == 87); EQ(f.txt(P_MODE), "Poly"); EQ(f.txt(P_PAN), "C");
    f.cc(7, 7, 110); f.mem[AD(0x30, 0x57, 0)] = {110}; f.msg({0xFA}); f.run(30); CHECK(f.s.trackVolume() == 110); CHECK(f.s.playing()); CHECK(f.s.touched() == P_VOL); shot(f, "1-synth-sound");
    // turning a filter knob before the page has ever been seen to change: the page follows the knob
    f.cc(7, 74, 40); f.mem[AD(0x31, 0x37, 3)] = {1, 32}; f.run(20); CHECK(f.s.page() == 1); EQ(f.txt(P_CUTOFF), "LP 24"); f.run(3000); EQ(f.txt(P_CUTOFF), "LP 24"); CHECK(f.s.page() == 1);
    f.cc(7, 71, 100); f.mem[AD(0x31, 0x37, 5)] = {0, 90}; f.cc(7, 73, 80); f.mem[AD(0x31, 0x17, 0x2C)] = {80}; f.cc(7, 75, 50); f.mem[AD(0x31, 0x17, 0)] = {50}; f.run(2000);
    EQ(f.txt(P_RESO), "100"); EQ(f.txt(P_ATTACK), "+16"); EQ(f.txt(P_DECAY), "-14"); f.cc(7, 74, 41); f.run(20); shot(f, "2-synth-filter-lp"); f.cc(7, 74, 100); f.run(20); EQ(f.txt(P_CUTOFF), "HP 36"); shot(f, "3-synth-filter-hp");
    // the page button
    f.mem[AD(1, 0x17, 0x30)] = {1}; f.run(600); f.mem[AD(1, 0x17, 0x30)] = {2}; f.run(500); CHECK(f.s.page() == 2); EQ(f.txt(P_REVERB), "40"); EQ(f.txt(P_EQHI), "0.0");
    f.cc(7, 20, 80); f.mem[AD(0x31, 0x17, 0x4D)] = {80}; f.cc(7, 21, 50); f.mem[AD(0x31, 0x17, 0x48)] = {50}; f.run(1200); EQ(f.txt(P_EQHI), "+8.0"); EQ(f.txt(P_EQLO), "-7.0"); shot(f, "4-synth-sends");
    f.cc(7, 74, 64); f.run(700); CHECK(f.s.page() == 2);                       // a recorded knob movement no longer flips the page
    f.mem[AD(1, 0x17, 0x30)] = {3}; f.mem[AD(0x31, 0x57, 0)] = {2}; f.run(900); CHECK(f.s.page() == 3); EQ(f.txt(P_ARP), "Up 2"); EQ(f.txt(P_ARPGATE), "100%"); EQ(f.txt(P_PORTA), "Off"); shot(f, "5-synth-arp");
    f.mem[AD(1, 0x17, 0x30)] = {0}; f.run(500);
    // another sound, chosen with the knob
    f.name(7, "Blaster Beam"); f.mem[AD(0x31, 0x17, 0x23)] = {0}; f.cc(7, 0, 63); f.cc(7, 32, 14); f.msg({0xC7, 99}); f.run(20); CHECK(f.s.soundName()[0]); std::string n = f.s.soundName(); f.name(7, n.c_str()); f.run(2500); EQ(f.s.soundName(), n); EQ(f.txt(P_MODE), "Mono"); EQ(f.txt(P_SOUND), "1892");
    // a user sound: only the machine knows its name
    f.name(7, "My own pad"); f.cc(7, 32, 33); f.msg({0xC7, 5}); f.run(1000); EQ(f.s.soundName(), "My own pad"); EQ(f.txt(P_SOUND), "User");
    // other tracks
    f.sel(0); f.run(700); CHECK(f.s.part() == 0); EQ(f.txt(P_PITCH), "0"); CHECK(f.s.trackVolume() == 80); shot(f, "6-drum");
    f.sel(9); f.mem[AD(1, 0x19, 0x30)] = {4}; f.run(900); EQ(f.txt(P_ALGO), "5"); shot(f, "7-dx-fm");
    f.sel(10); f.run(1500); EQ(f.s.soundName(), "Singing - Female - Ah"); EQ(f.txt(P_LEVEL), "100"); shot(f, "8-sampler");
    f.mem[AD(1, 0x10, 0x28)] = {1}; f.run(3500); EQ(f.s.soundName(), "Riser - Noise 1"); EQ(f.txt(P_LEVEL), "101"); CHECK(f.s.element() == 1);
    f.mem[AD(1, 0x1A, 0x30)] = {3}; f.run(900); EQ(f.txt(P_END), "2.13s"); EQ(f.txt(P_LOOP), "On"); shot(f, "9-sampler-loop");
    f.mem[AD(1, 0x1A, 0x30)] = {4}; f.run(900); EQ(f.txt(P_PEGAL), "+50"); shot(f, "10-sampler-pitch");
    // a drum kit
    f.mem[AD(1, 0x12, 0x3C)] = {3}; f.sx(AD(1, 0x12, 0x3C), {3}); f.sel(2); f.run(1800); CHECK(f.s.engine(2) == E_KIT); EQ(f.txt(P_LEVEL), "100"); shot(f, "11-kit");
    f.sel(7); f.run(300); f.s.disconnected(); CHECK(!f.s.answers()); }
  { Fake f; f.txsx = false; f.mem[AD(0, 0, 0x13)] = {0}; f.s.connected(f.t); f.run(5000); CHECK(f.s.answers()); CHECK(f.mem[AD(0, 0, 0x13)] == V{0x70}); EQ(f.s.soundName(), "InsideTheWormhole"); }   // out of the box: switches its sending on
  // the name must be there without touching the sound, on every track, however it arrives
  auto spell = [](Fake& f, int p, const char* n) { for (int c = 0; c < 21; c++) f.mem[AD(0x31, p, c / 7 * 8 + 1 + c % 7)] = V{(uint8_t)(c < (int)strlen(n) ? n[c] : 0)}; };
  { Fake f; f.stampAll = true; f.s.connected(f.t); f.run(1500); EQ(f.s.soundName(), "InsideTheWormhole"); f.run(3000); f.sel(9); f.run(20); EQ(f.s.soundName(), "FM Digital Brass"); f.sel(0); f.run(20); EQ(f.s.soundName(), "Tight Punchy Kick 2"); }
  { Fake f; f.mem.erase(AD(1, 0x10, 0x18)); for (int p = 0; p < 10; p++) { f.mem.erase(AD(1, 0x10 | p, 0x35)); spell(f, p, p == 7 ? "My own pad" : "Tight Punchy Kick 2"); } f.s.connected(f.t); f.run(2500); EQ(f.s.soundName(), "My own pad"); EQ(f.txt(P_SOUND), "User"); f.sel(0); { int k = 50; f.run(50); while (!f.s.soundName()[0] && k < 9000) { f.run(50); k += 50; } printf("name by letters after %d ms\n", k); } f.run(300); EQ(f.s.soundName(), "Tight Punchy Kick 2"); EQ(f.txt(P_SOUND), "2"); CHECK(f.s.trackVolume() == 80); }
  { Fake f; for (int p = 0; p < 10; p++) f.mem.erase(AD(1, 0x10 | p, 0x35)); f.mem[AD(1, 0x17, 0x33)] = {7, 11}; f.mem[AD(1, 0x11, 0x33)] = {0x52, 0x65}; f.s.connected(f.t); f.run(2500); EQ(f.s.soundName(), "Fat Sine"); f.run(8000); EQ(f.txt(P_MODE), "Poly"); f.sel(1); f.run(1500); EQ(f.s.soundName(), ""); f.sel(7); f.run(20);
    f.cc(7, 0, 63); f.cc(7, 32, 14); f.msg({0xC7, 99}); f.run(3000); EQ(f.txt(P_SOUND), "1892"); }
  { Fake f; const uint32_t PADS = AD(1, 0x10, 0x18); f.mem[PADS] = {0}; f.s.connected(f.t); f.run(4000);   // the category map
    auto jump = [&](int n) { f.name(7, "x"); f.mem.erase(AD(1, 0x17, 0x35)); f.cc(7, 0, 63); f.cc(7, 32, n / 128); f.msg({0xC7, (uint8_t)(n % 128)}); f.run(30); };
    CHECK(!f.s.mapShown()); f.s.toggleMap(); f.run(20); CHECK(f.s.mapShown()); CHECK(f.s.categoryKey() == 14); shot(f, "12-map-synth"); f.s.toggleMap(); f.run(20); CHECK(!f.s.mapShown());
    f.s.toggleMap(); f.run(11000); CHECK(!f.s.mapShown());                    // opened by touch, it closes by itself
    f.sx(PADS, {9}); f.mem[PADS] = {9}; f.run(200); CHECK(!f.s.mapShown());   // the first time the value means nothing yet
    jump(855); CHECK(f.s.mapMode() == 9); CHECK(f.s.mapShown()); CHECK(f.s.categoryKey() == 0);
    f.mem[PADS] = {0}; f.sx(PADS, {0}); f.run(300); CHECK(!f.s.mapShown());
    f.mem[PADS] = {9}; f.run(400); CHECK(f.s.mapShown());                     // held again, and not announced: seen by asking
    f.mem[PADS] = {2}; f.run(400); CHECK(!f.s.mapShown());
    f.mem[PADS] = {0}; f.run(400); jump(900); jump(1932 - 200); CHECK(f.s.mapMode() == 9); f.mem[PADS] = {5}; f.run(400); jump(1000); jump(1001); CHECK(f.s.mapMode() == 9);
    f.mem[PADS] = {9}; f.run(400); f.sel(0); f.run(300); CHECK(f.s.categoryKey() == 0); shot(f, "13-map-drum"); f.sel(10); f.run(3500); shot(f, "14-map-sampler"); }
  { // the DX editor and saving, through the touch screen
    Fake f; f.s.connected(f.t); f.sel(9); f.run(4000); CHECK(f.s.part() == 9);
    auto OP = [&](int o, int al) { return (int)f.mem[AD(0x49, o << 4 | 9, al)][0]; };
    auto hold = [&](int x, int y, int ms) { for (int i = 0; i < ms; i += 25) { ui.touch(f.s, true, x, y, f.t); f.run(25); } };
    auto up = [&] { ui.touch(f.s, false, 0, 0, f.t); f.run(25); };
    auto tap = [&](int x, int y) { hold(x, y, 50); up(); };
    int w0 = f.writes;
    CHECK(!f.s.canSave()); tap(200, 14); CHECK(f.saves == 0); CHECK(f.s.mapShown()); tap(200, 14); CHECK(!f.s.mapShown());   // no SAVE button yet: that spot is the header
    tap(140, 14); CHECK(f.s.editing()); f.run(800); CHECK(f.s.opValue(S_LEVEL) == 100); f.run(8000); for (int o = 0; o < NOPS; o++) for (int i = 0; i < (o == OP_ALL ? NGDEFS : NOPDEFS); i++) CHECK(f.s.opValueOf(o, i) != NEVER); CHECK(f.writes == w0); shot(f, "15-dx-level");
    tap(289, 207); f.run(400); CHECK(f.s.opValue(S_LEVEL) == 101); CHECK(OP(0, 0x13) == 101); CHECK(f.s.opState(S_LEVEL) == Seqtrak::O_CONFIRMED); CHECK(f.s.canSave()); CHECK(f.s.canUndo());
    hold(30, 207, 1200); up(); f.run(400); CHECK(OP(0, 0x13) < 97 && OP(0, 0x13) > 85); CHECK(f.s.opValue(S_LEVEL) == OP(0, 0x13));
    // slide on operator 2, with a wild last reading
    tap(58, 88); CHECK(f.s.op() == 1); f.run(500); int before = f.writes;
    for (int x = 100; x <= 160; x += 5) { ui.touch(f.s, true, x, 207, f.t); f.run(25); } hold(160, 207, 100); ui.touch(f.s, true, 300, 20, f.t); f.run(25); up(); f.run(500);
    CHECK(f.s.opValue(S_LEVEL) == 64); CHECK(OP(1, 0x13) == 64); CHECK(OP(0, 0x13) != 64); CHECK(f.writes - before <= 16); shot(f, "16-dx-changed");
    // the second page
    tap(250, 88); CHECK(f.s.opPage() == 1); tap(280, 165); CHECK(f.s.opSel() == S_DETUNE); tap(30, 207); f.run(400); CHECK(OP(1, 0x1C) == 63); char b[16]; f.s.opText(S_DETUNE, b, 16); EQ(std::string(b), "-1"); shot(f, "17-dx-pitch");
    tap(20, 165); tap(289, 207); f.run(400); CHECK(OP(1, 0x19) == 1); f.s.opText(S_MODE, b, 16); EQ(std::string(b), "Fixed"); tap(100, 165); hold(500, 207, 50); up(); CHECK(OP(1, 0x1A) == 2);
    // the other operator, off screen, is restored too
    tap(20, 88); tap(296, 88); f.run(900); CHECK(OP(0, 0x13) == 100); CHECK(OP(1, 0x13) == 80); CHECK(OP(1, 0x19) == 0); CHECK(OP(1, 0x1C) == 64); CHECK(!f.s.canUndo()); CHECK(!f.s.canSave());
    // the other pages, and the settings of the whole sound
    tap(280, 120); CHECK(f.s.opPage() == 2); shot(f, "24-dx-env-rates"); tap(280, 120); shot(f, "25-dx-env-levels"); tap(180, 165); tap(289, 207); f.run(300); CHECK(OP(0, 0x08) == 61);
    tap(280, 120); CHECK(f.s.opPageDef().n == 5); tap(90, 165); tap(289, 207); f.run(300); CHECK(OP(0, 0x0E) == 1); shot(f, "26-dx-keys"); tap(280, 120); tap(20, 165); tap(30, 207); f.run(300); CHECK(OP(0, 0) == 0); shot(f, "27-dx-switches"); tap(280, 120); CHECK(f.s.opPage() == 0);
    auto G = [&](int al) { return (int)f.mem[AD(0x48, 9, al)][0]; };
    tap(170, 88); CHECK(f.s.op() == OP_ALL); CHECK(f.s.opPage() == 0); tap(289, 207); f.run(700); CHECK(G(0) == 5); CHECK(f.s.opState(G_ALGO) == Seqtrak::O_CONFIRMED); shot(f, "28-dx-algo");
    f.mem[AD(0x48, 9, 0)] = {8}; f.cc(9, 116, 8); f.run(400); CHECK(f.s.opValue(G_ALGO) == 8);                 // the knob on the machine moves it too
    for (int a = 0; a < 12; a++) { f.mem[AD(0x48, 9, 0)] = {(uint8_t)a}; f.cc(9, 116, a); f.run(60); char nm[16]; snprintf(nm, 16, "algo-%d", a + 1); shot(f, nm); }
    tap(250, 88); tap(20, 165); tap(289, 207); f.run(300); CHECK(G(4) == 1); f.s.opText(G_WAVE, b, 16); EQ(std::string(b), "Tri"); shot(f, "29-dx-lfo"); tap(250, 88); shot(f, "30-dx-peg"); tap(250, 88); tap(20, 165); hold(500, 207, 50); up(); for (int x = 200; x > 60; x -= 10) hold(x, 207, 25); hold(62, 207, 75); up(); f.run(300); CHECK(G(0x0E) == 16); f.s.opText(G_L1, b, 16); EQ(std::string(b), "-48");
    tap(296, 88); f.run(1500); CHECK(G(0) == 4); CHECK(G(4) == 0); CHECK(G(0x0E) == 90); CHECK(OP(0, 0) == 1); CHECK(OP(0, 0x08) == 60); CHECK(OP(0, 0x0E) == 0); CHECK(!f.s.canUndo());
    tap(250, 88); CHECK(f.s.opPage() == 0); tap(20, 88); CHECK(f.s.op() == 0); tap(250, 88); f.run(300);
    // a change that is lost is sent again; one that is never taken shows the real value
    tap(210, 88); tap(20, 165); f.loseNext = 1; tap(289, 207); f.run(900); CHECK(OP(0, 0x13) == 101); CHECK(f.s.opState(S_LEVEL) == Seqtrak::O_CONFIRMED);
    f.deaf = true; tap(289, 207); f.run(1500); CHECK(f.s.opValue(S_LEVEL) == 101); CHECK(f.s.opState(S_LEVEL) == Seqtrak::O_REFUSED); shot(f, "18-dx-refused"); f.deaf = false;
    // saving: not while playing, then no answer, a strange answer, and success
    f.msg({0xFA}); f.mem[AD(1, 0x10, 0x20)] = {1}; f.run(30); tap(200, 14); CHECK(f.saves == 0); CHECK(f.s.saving() == SV_STOP); shot(f, "19-save-playing"); f.msg({0xFC}); f.mem[AD(1, 0x10, 0x20)] = {0}; f.run(4500); CHECK(f.s.saving() == SV_NONE);
    f.saveMode = 0; tap(200, 14); CHECK(f.saves == 1); shot(f, "20-saving"); f.run(4200); CHECK(f.s.saving() == SV_FAIL); CHECK(f.s.canSave()); shot(f, "21-save-failed"); tap(100, 200); CHECK(f.s.saving() == SV_NONE); CHECK(f.s.opValue(S_LEVEL) == 101);
    f.saveMode = 2; tap(200, 14); f.run(600); CHECK(f.s.saving() == SV_FAIL); EQ(std::string(f.s.saveNote()), "Answer: 09 03"); tap(100, 200);
    tap(289, 207); f.saveMode = 1; tap(200, 14); f.run(900); CHECK(f.s.saving() == SV_OK); CHECK(f.saves == 3); CHECK(OP(0, 0x13) == 102); shot(f, "22-saved"); f.run(1500); EQ(f.s.soundName(), "FM Digital Bra_edit01"); CHECK(!f.s.canSave()); CHECK(!f.s.canUndo());
    tap(200, 14); CHECK(f.saves == 3); tap(200, 14); f.run(4000);
    // a knob on the machine also counts as a change; loading a sound forgets it
    f.run(3000); f.cc(9, 74, 30); f.run(50); CHECK(f.s.canSave()); f.saveMode = 3; f.name(9, "Other_edit02"); tap(200, 14); f.run(1500); CHECK(f.s.saving() == SV_OK); EQ(f.s.soundName(), "Other_edit02"); CHECK(!f.s.canSave());
    f.run(5000); tap(289, 207); f.run(300); CHECK(f.s.canSave()); f.cc(9, 0, 63); f.cc(9, 32, 15); f.msg({0xC9, 20}); f.run(30); CHECK(!f.s.canSave()); CHECK(!f.s.canUndo()); f.run(2500);
    CHECK(f.s.opValue(f.s.opSel()) != NEVER);
    // other tracks: no editor; volume does not count as a change of the sound; drums can be saved, kits cannot
    f.sel(0); f.run(1500); CHECK(!f.s.editing()); f.cc(0, 7, 20); f.run(20); CHECK(!f.s.canSave()); f.cc(0, 25, 70); f.run(20); CHECK(f.s.canSave()); shot(f, "23-drum-save");
    f.mem[AD(1, 0x10, 0x3C)] = {3}; f.sx(AD(1, 0x10, 0x3C), {3}); f.run(50); CHECK(!f.s.canSave()); }
  { // the layers of a synth sound
    Fake f; f.synth(7); f.synth(8, 2, 9); f.s.connected(f.t); f.run(3000); int w0 = f.writes;
    auto M = [&](int h, int o, int al, int p = 7) { V v = f.mem[AD(h, o << 4 | p, al)]; return v.size() == 2 ? v[0] << 7 | v[1] : (int)v[0]; };
    auto hold = [&](int x, int y, int ms) { for (int i = 0; i < ms; i += 25) { ui.touch(f.s, true, x, y, f.t); f.run(25); } };
    auto up = [&] { ui.touch(f.s, false, 0, 0, f.t); f.run(25); };
    auto tap = [&](int x, int y) { hold(x, y, 50); up(); };
    auto layer = [&](int o) { tap(16 + o * 28, 88); CHECK(f.s.op() == o); };
    auto all = [&] { tap(248, 88); CHECK(f.s.op() == LAY_ALL); };
    auto open = [&](int k) { tap(50, 120); CHECK(f.s.opMenu()); tap(40 + k % 4 * 79, 120 + k / 4 * 33); CHECK(!f.s.opMenu()); CHECK(f.s.opPage() == k); };
    auto cell = [&](int k) { int n = f.s.opPageDef().n; tap(k * 320 / n + 160 / n, 165); CHECK(f.s.opCell() == k); };
    auto T = [&](int i) { char b[24]; f.s.opText(i, b, 24); return std::string(b); };
    auto plus = [&] { tap(289, 207); f.run(400); }; auto minus = [&] { tap(30, 207); f.run(400); };
    tap(140, 14); CHECK(f.s.editing()); f.run(400); for (int k : {Y_ON, Y_LEVEL, Y_PAN, Y_LVEL}) CHECK(f.s.opValue(k) != NEVER);
    f.run(3500); for (int i = 0; i < NYDEFS; i++) CHECK(f.s.opValue(i) != NEVER); for (int o = 0; o < 8; o++) CHECK(f.s.opValueOf(o, Y_LEVEL) == 110 - o * 12); CHECK(f.writes == w0); CHECK(!f.s.canUndo()); CHECK(!f.s.canSave());
    EQ(T(Y_LVEL), "+26"); EQ(T(Y_FTYPE), "LP 24D"); EQ(T(Y_EF2), "7.4k"); EQ(T(Y_EG1), "+6.0"); EQ(T(Y_EG2), "-5.2"); EQ(T(Y_KHI), "B2"); EQ(T(Y_PKEY), "100%"); EQ(T(Y_CUT), "190"); EQ(T(Y_FL1), "+127");
    cell(1); CHECK(f.s.opSel() == Y_LEVEL); shot(f, "40-layer"); plus(); CHECK(M(0x41, 0, 0x2E) == 111); CHECK(f.s.opState(Y_LEVEL) == Seqtrak::O_CONFIRMED); CHECK(f.s.canSave()); CHECK(M(0x41, 1, 0x2E) == 98); shot(f, "41-layer-changed");
    layer(4); f.run(2500); shot(f, "42-layer-off"); cell(0); plus(); CHECK(M(0x41, 4, 0) == 1); CHECK(M(0x41, 0, 0) == 1);
    tap(50, 120); shot(f, "43-menu"); int before = f.writes; tap(300, 230); CHECK(f.s.opMenu()); hold(289, 207, 25); up(); tap(50, 120 + 33 * 3 + 20); CHECK(f.writes == before);
    if (f.s.opMenu()) tap(40, 120);
    layer(0); f.run(1500);
    static const char* const NM[] = {"layer", "wave", "tuning", "filter", "filter2", "amp-times", "amp-levels", "filt-times", "filt-levels", "lfo", "lfo-depth", "pitch-times", "pitch-levels", "eq", "range"};
    CHECK(f.s.opPages() == 15);
    for (int k = 0; k < 15; k++) { open(k); char n[40]; snprintf(n, sizeof n, "5%c-%s", 'a' + k, NM[k]); shot(f, n); }
    tap(280, 120); CHECK(f.s.opPage() == 0); tap(150, 120); CHECK(f.s.opPage() == 14);
    // waves: two bytes, the name, quicker when held; a user's own sample stays as it is
    open(1); { const char* c; EQ(std::string(f.s.waveName(&c)), std::string(f.s.waveName(&c))); printf("wave 1034: %s (%s)\n", f.s.waveName(&c), c); }
    cell(0); plus(); CHECK(M(0x41, 0, 3) == 1035); CHECK(f.mem[AD(0x41, 0x07, 3)].size() == 2); hold(289, 207, 4000); up(); f.run(400); CHECK(M(0x41, 0, 3) > 1090); CHECK(M(0x41, 0, 3) == f.s.opValue(Y_WAVE));
    for (int x = 200; x <= 240; x += 5) hold(x, 207, 25); hold(500, 207, 75); up(); f.run(400); CHECK(M(0x41, 0, 3) == 2024); shot(f, "60-wave-long");
    layer(2); f.run(1500); shot(f, "61-wave-user"); plus(); CHECK(M(0x41, 2, 3) == 745); layer(0);
    // the filter type skips numbers that mean nothing; a two-byte value crosses 127
    open(3); cell(0); CHECK(f.s.opValue(Y_FTYPE) == 0); for (int i = 0; i < 9; i++) plus(); CHECK(M(0x42, 0, 0) == 10); minus(); CHECK(M(0x42, 0, 0) == 8); hold(289, 207, 2500); up(); f.run(400); CHECK(M(0x42, 0, 0) == 21); minus(); CHECK(M(0x42, 0, 0) == 19); for (int i = 0; i < 9; i++) minus();
    cell(1); for (int x = 200; x >= 160; x -= 5) hold(x, 207, 25); hold(161, 207, 75); up(); f.run(400); int cu = f.s.opValue(Y_CUT); CHECK(cu > 124 && cu < 133); CHECK(M(0x42, 0, 1) == cu);
    static const int TY[] = {0, 2, 4, 6, 8, 11, 12, 14, 16, 21}; for (int ty : TY) { f.mem[AD(0x42, 7, 0)] = {(uint8_t)ty}; f.run(2500); CHECK(f.s.opValue(Y_FTYPE) == ty); char n[20]; snprintf(n, 20, "filter-%02d", ty); shot(f, n); }
    // the whole sound: a target that is an effect setting is shown as such, and comes back with UNDO
    all(); f.run(900); shot(f, "62-all-amp"); CHECK(f.s.opPages() == 5); open(4); f.run(400); EQ(T(Z_T2), "Effect"); EQ(T(Z_T1), "Level"); shot(f, "63-all-moves"); cell(2); plus(); CHECK(M(0x31, 4, 0x0E) == 64); EQ(T(Z_T2), "Level");
    open(2); for (int wv = 0; wv < 13; wv++) { f.mem[AD(0x31, 0x47, 1)] = {(uint8_t)wv}; f.run(1200); CHECK(f.s.opValue(Z_WAVE) == wv); char n[20]; snprintf(n, 20, "slfo-%02d", wv); shot(f, n); }
    f.cc(7, 73, 90); f.mem[AD(0x31, 0x17, 0x2C)] = {90}; f.run(30); CHECK(f.s.opValue(Z_AA) == 90); open(1); shot(f, "64-all-filter");
    tap(296, 88); f.run(4000); CHECK(!f.s.canUndo()); CHECK(M(0x31, 4, 0x0E) == 12); CHECK(M(0x41, 0, 0x2E) == 110); CHECK(M(0x41, 4, 0) == 0); CHECK(M(0x41, 0, 3) == 1034); CHECK(M(0x42, 0, 0) == 0); CHECK(M(0x42, 0, 1) == 190); CHECK(M(0x31, 1, 0x2C) == 64);
    // a lost change goes out again, one that is refused shows the real value
    layer(0); open(0); cell(1); f.loseNext = 1; tap(289, 207); f.run(900); CHECK(M(0x41, 0, 0x2E) == 111); f.deaf = true; tap(289, 207); f.run(1500); CHECK(f.s.opValue(Y_LEVEL) == 111); CHECK(f.s.opState(Y_LEVEL) == Seqtrak::O_REFUSED); f.deaf = false;
    // SYNTH 2 has its own layers; what was changed on SYNTH 1 is still there to undo or save
    tap(289, 207); f.sel(8); f.run(1500); CHECK(f.s.part() == 8 && f.s.editing()); CHECK(!f.s.canUndo()); CHECK(f.s.opValue(Y_LEVEL) == 110); CHECK(M(0x41, 0, 0x2E) == 112); CHECK(M(0x41, 0, 0x2E, 8) == 110); cell(1); plus(); layer(3); f.run(2500); CHECK(M(0x41, 0, 0x2E, 8) == 111);
    f.sel(9); f.run(3000); CHECK(f.s.editing()); CHECK(f.s.op() == 0); CHECK(f.s.opPages() == 6); CHECK(!f.s.canUndo()); shot(f, "65-dx-now"); tap(50, 120); shot(f, "66-dx-menu"); tap(50, 120);
    f.sel(10); f.run(500); CHECK(!f.s.canEdit()); CHECK(!f.s.editing());
    f.sel(7); f.run(500); CHECK(f.s.canUndo()); CHECK(f.s.op() == 0); f.saveMode = 1; tap(200, 14); f.run(900); CHECK(f.s.saving() == SV_OK); CHECK(!f.s.canUndo()); CHECK(!f.s.canSave()); f.run(5000);
    // another sound: read again, nothing left of the old one
    plus(); CHECK(f.s.canUndo()); f.synth(7, 1, 40); f.cc(7, 0, 63); f.cc(7, 32, 14); f.msg({0xC7, 99}); f.run(30); CHECK(!f.s.canUndo()); CHECK(f.s.opValue(Y_LEVEL) == NEVER); { int k = 0; while (f.s.opValueOf(1, Y_ON) == NEVER && k < 9000) { f.run(50); k += 50; } printf("all layers after %d ms\n", k); } f.run(300); CHECK(f.s.opValue(Y_LEVEL) == 110); CHECK(f.s.opValueOf(1, Y_ON) == 0); CHECK(!f.s.canSave());
    // a drum track that holds a synth sound; a plain drum has no editor
    for (int p : {0, 1}) { f.synth(p, 1); f.mem[AD(1, 0x10 | p, 0x3C)] = {2}; f.sx(AD(1, 0x10 | p, 0x3C), {2}); }
    f.sel(2); f.run(900); CHECK(!f.s.canEdit()); f.sel(0); f.run(2500); CHECK(f.s.editing()); CHECK(f.s.opValue(Y_LEVEL) == 110); open(0); cell(1); plus(); CHECK(M(0x41, 0, 0x2E, 0) == 111); shot(f, "67-drum-layers");
    f.sel(1); f.run(2500); CHECK(!f.s.canUndo()); CHECK(f.s.opValue(Y_LEVEL) == 110); minus(); CHECK(M(0x41, 0, 0x2E, 1) == 109); CHECK(M(0x41, 0, 0x2E, 0) == 111); f.sel(0); f.run(2500); CHECK(f.s.canSave()); CHECK(f.s.opValue(Y_LEVEL) == 111);
    int a = f.asked; f.run(10000); printf("questions per second when idle in the editor: %.1f\n", (f.asked - a) / 10.0);
    f.sel(7); f.run(9000); int n = 0; for (auto& x : f.mem) if (x.second.size() == 2 && (x.first >> 16 == 0x41 || x.first >> 16 == 0x42)) n++; CHECK(n > 0); }
  { // the type of a drum track
    Fake f; f.s.connected(f.t); f.run(3000);
    auto tap = [&](int x, int y) { for (int i = 0; i < 2; i++) { ui.touch(f.s, true, x, y, f.t); f.run(25); } ui.touch(f.s, false, 0, 0, f.t); f.run(25); };
    const int DRUM = 50, KIT = 160, SYN = 270, NAME = 50;
    CHECK(!f.s.canRetype()); tap(NAME, 12); CHECK(f.s.retype() == RT_NONE); CHECK(f.s.mapShown()); tap(NAME, 12);     // not on SYNTH 1
    f.sel(0); f.run(1500); shot(f, "70-drum"); tap(NAME, 12); CHECK(f.s.retype() == RT_PICK); shot(f, "71-type-pick"); tap(DRUM, 130); CHECK(f.s.retype() == RT_NONE);   // it is one already
    tap(NAME, 12); tap(80, 210); CHECK(f.s.retype() == RT_NONE); tap(NAME, 12); tap(SYN, 130); CHECK(f.s.retype() == RT_ASK); CHECK(f.s.retypeTo() == 2); shot(f, "72-type-ask"); tap(160, 130); CHECK(f.s.retype() == RT_ASK); tap(80, 210); CHECK(f.s.retype() == RT_NONE); CHECK(f.retypes == 0);
    tap(NAME, 12); tap(SYN, 130); f.run(21000); CHECK(f.s.retype() == RT_NONE);                                      // forgotten
    tap(NAME, 12); tap(SYN, 130); f.sel(1); f.run(100); CHECK(f.s.retype() == RT_NONE); f.sel(0); f.run(1500);           // another track was chosen
    // not while playing
    f.msg({0xFA}); f.mem[AD(1, 0x10, 0x20)] = {1}; f.run(30); tap(NAME, 12); tap(SYN, 130); tap(240, 210); CHECK(f.s.retype() == RT_STOP); CHECK(f.retypes == 0); shot(f, "73-type-stop"); f.msg({0xFC}); f.mem[AD(1, 0x10, 0x20)] = {0}; f.run(100);
    tap(240, 210); CHECK(f.s.retype() == RT_WAIT); shot(f, "74-type-wait"); tap(240, 210); f.run(1500); CHECK(f.retypes == 1); CHECK(f.s.retype() == RT_OK); shot(f, "75-type-ok"); f.run(3500);
    CHECK(f.s.retype() == RT_NONE); CHECK(f.s.engine(0) == E_SYNTH); EQ(f.s.soundName(), "Init Synth"); CHECK(f.s.canEdit()); CHECK(f.mem[AD(1, 0x11, 0x3C)] == V{1}); shot(f, "76-now-synth"); tap(140, 14); f.run(3000); CHECK(f.s.opValue(Y_LEVEL) == 110); tap(120, 165); tap(289, 207); f.run(300); CHECK(f.s.canSave());
    // over the editor: to a kit, whose answer is lost; the editor and its changes are gone
    f.retypeMode = 3; tap(NAME, 12); CHECK(f.s.retype() == RT_PICK); shot(f, "77-type-from-synth"); tap(KIT, 130); CHECK(f.s.retypeTo() == 3); tap(240, 210); f.run(3000); CHECK(f.retypes == 2); CHECK(f.s.engine(0) == E_KIT); f.run(3000); EQ(f.s.soundName(), "Basic Kit"); EQ(f.txt(P_LEVEL), "111"); CHECK(!f.s.editing()); CHECK(!f.s.canSave()); shot(f, "78-now-kit");
    // refused, and no answer at all: sent once, and the screen keeps the real type
    f.retypeMode = 2; tap(NAME, 12); tap(DRUM, 130); tap(240, 210); f.run(500); CHECK(f.s.retype() == RT_FAIL); EQ(std::string(f.s.retypeNote()), "Leave the mixer or Song mode"); shot(f, "79-type-refused"); tap(80, 210); CHECK(f.s.retype() == RT_NONE); CHECK(f.s.engine(0) == E_KIT);
    f.retypeMode = 1; tap(NAME, 12); tap(DRUM, 130); tap(240, 210); f.run(7000); CHECK(f.s.retype() == RT_WAIT); f.run(1500); CHECK(f.s.retype() == RT_FAIL); CHECK(f.retypes == 4); tap(80, 210);
    f.retypeMode = 0; tap(NAME, 12); tap(DRUM, 130); tap(240, 210); f.run(5000); CHECK(f.s.engine(0) == E_DRUM); EQ(f.s.soundName(), "Tight Punchy Kick 1"); CHECK(f.retypes == 5);
    // changed on the machine itself
    f.mem[AD(1, 0x13, 0x3C)] = {2}; f.name(3, "Init Synth"); f.synth(3, 1); f.sx(AD(1, 0x33, 0), {3, 2}); f.sx(AD(1, 0x33, 1), {3, 0}); f.run(500); f.sel(3); f.run(2500); CHECK(f.s.engine(3) == E_SYNTH); EQ(f.s.soundName(), "Init Synth"); CHECK(f.s.retype() == RT_NONE);
    // lost questions
    f.drop = 3; tap(NAME, 12); tap(DRUM, 130); tap(240, 210); f.run(9000); CHECK(f.s.engine(3) == E_DRUM); CHECK(f.retypes == 6); }
  { // muted tracks
    Fake f; f.s.connected(f.t); f.run(2500); CHECK(!f.s.muted()); f.mem[AD(0x30, 0x57, 0x29)] = {125}; f.run(900); CHECK(f.s.muted()); shot(f, "80-muted");
    f.sel(8); f.run(400); CHECK(!f.s.muted()); f.mem[AD(0x30, 0x50, 0x29)] = {125}; f.sel(0); f.run(400); CHECK(f.s.muted()); shot(f, "81-muted-drum"); f.mem[AD(0x30, 0x50, 0x29)] = {0}; f.run(900); CHECK(!f.s.muted());
    f.mem[AD(0x30, 0x40, 0x63)] = {2}; f.sel(10); f.run(1500); CHECK(!f.s.muted()); f.mem[AD(1, 0x10, 0x28)] = {1}; f.run(3500); CHECK(f.s.element() == 1); CHECK(f.s.muted()); f.mem[AD(0x30, 0x40, 0x63)] = {0}; f.run(1200); CHECK(!f.s.muted());
    f.sel(7); f.run(500); CHECK(f.s.muted()); f.s.toggleEdit(); f.run(3000); f.mem[AD(0x30, 0x57, 0x29)] = {0}; f.run(1200); CHECK(!f.s.muted());
    f.mem[AD(1, 0x16, 0x3C)] = {3}; f.mem[AD(1, 0x16, 0x3D)] = {6}; f.sx(AD(1, 0x16, 0x3C), {3}); f.sel(6); f.run(3000); CHECK(f.s.element() == 6); shot(f, "82-long-name"); }
  { Fake f; f.synth(7); f.drop = 4; f.s.connected(f.t); f.run(3000); f.s.toggleEdit(); f.run(9000); for (int i = 0; i < NYDEFS; i++) CHECK(f.s.opValue(i) != NEVER); }
  { Fake f; f.synth(7); f.mem.erase(AD(0x41, 7, 0x15)); f.mem.erase(AD(0x42, 7, 0x33)); f.s.connected(f.t); f.run(3000); f.s.toggleEdit(); f.run(9000); for (int i = 0; i < NYDEFS; i++) CHECK(i == Y_WAIT || i == Y_EQQ || f.s.opValue(i) != NEVER); EQ(f.txt(P_MODE), "Poly"); }   // silent settings do not hold up the rest
  { Fake f; f.drop = 5; f.s.connected(f.t); f.run(5000); EQ(f.s.soundName(), "InsideTheWormhole"); EQ(f.txt(P_MODE), "Poly"); f.sel(3); f.run(1500); CHECK(f.s.trackVolume() == 83); EQ(f.txt(P_PITCH), "0"); }   // one answer in five lost
  { Fake f; f.mem.erase(AD(1, 0x17, 0x30)); f.s.connected(f.t); f.run(4000); f.s.turnPage(1); f.run(800); EQ(f.txt(P_ATTACK), "0"); }   // no page register: the touch screen still works
  { Fake f; f.s.connected(f.t); f.run(3000); int a = f.asked; f.run(10000); printf("questions per second when idle: %.1f\n", (f.asked - a) / 10.0); }
  printf(bad ? "%d FAILED\n" : "all passed\n", bad); return bad != 0;
}
