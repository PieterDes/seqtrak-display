#include "seqtrak.h"
#include <stdio.h>
#include <stdlib.h>
#include "presets.h"
#include "waves.h"

// ---------------------------------------------------------------- the machine's knob pages
// Yamaha SEQTRAK User Guide, chapter 9, and Data List "Sound design parameter list".
static const PageDef PG_DRUM[] = {
    {"Sound", {P_SOUND, P_PITCH, P_PAN, P_VOL}},
    {"Envelope + filter", {P_ATTACK, P_DECAY, P_CUTOFF, P_RESO}},
    {"Sends + EQ", {P_REVERB, P_DELAY, P_EQHI, P_EQLO}}};
static const PageDef PG_KIT[] = {
    {"Kit sound", {P_SOUND, P_PITCH, P_PAN, P_LEVEL}}, PG_DRUM[1], PG_DRUM[2]};
static const PageDef PG_SYNTH[] = {
    {"Sound", {P_SOUND, P_MODE, P_PAN, P_VOL}}, PG_DRUM[1], PG_DRUM[2],
    {"Glide + arpeggio", {P_PORTA, P_ARP, P_ARPGATE, P_ARPSPEED}},
    {"FM", {P_ALGO, P_MODAMT, P_MODFREQ, P_MODFB}}};      // DX only
static const PageDef PG_SMP[] = {
    {"Sample", {P_SOUND, P_PITCH, P_PAN, P_LEVEL}}, PG_DRUM[1], PG_DRUM[2],
    {"Start / end / loop", {P_START, P_END, P_LOOP, P_LOOPLEN}},
    {"Pitch envelope", {P_PEGAL, P_PEGAT, P_PEGDL, P_PEGDT}}};

static const char* const PARTS[NPARTS] = {"KICK", "SNARE", "CLAP", "HAT 1", "HAT 2", "PERC 1",
                                          "PERC 2", "SYNTH 1", "SYNTH 2", "DX", "SAMPLER"};
static const char* const ARPS[16] = {"Off", "Up", "Up 2", "Down", "Dn 2", "Rnd", "Rnd 2", "U/D A",
                                     "U/D A2", "U/D B", "U/D B2", "Thumb", "Unison", "Chord1", "Chord2", "Played"};
static const char* const SPEEDS[10] = {"200%", "150%", "133%", "100%", "75%", "66%", "50%", "38%", "33%", "25%"};
static const char* const MODES[3] = {"Mono", "Poly", "Chord"};

#define A(h, m, l) ((uint32_t)(h) << 16 | (uint32_t)(m) << 8 | (uint32_t)(l))
static const uint32_t A_TEMPO = A(0x30, 0x40, 0x76), A_PART = A(0x01, 0x10, 0x27), A_PLAY = A(0x01, 0x10, 0x20),
                      A_SMPEL = A(0x01, 0x10, 0x28), A_BTCC = A(0x00, 0x00, 0x13), A_BTSX = A(0x00, 0x00, 0x14),
                      A_PROJ = A(0x01, 0x10, 0x15), A_PADS = A(0x01, 0x10, 0x18),
                      A_SAVE = A(0x01, 0x32, 0x01), A_SAVED = A(0x01, 0x32, 0x03),   // see README: how saving works
                      A_RETYPE = A(0x01, 0x33, 0x00), A_RETYPED = A(0x01, 0x33, 0x01);
static uint32_t aMute(int p) { return A(0x30, 0x50 | p, 0x29); }
static const uint32_t A_SMPMUTE = A(0x30, 0x40, 0x63);
static uint32_t aType(int p) { return A(0x01, 0x10 | p, 0x3C); }
static uint32_t aName(int p) { return A(0x01, 0x10 | p, 0x35); }
static uint32_t aNumber(int p) { return A(0x01, 0x10 | p, 0x33); }
static uint32_t aPage(int p) { return A(0x01, 0x10 | p, 0x30); }
static uint32_t aKitEl(int p) { return A(0x01, 0x10 | p, 0x3D); }

struct OpSet { const OpDef* def; int n; const OpPage* page; int pages; };
static const OpSet& setOf(int part, bool all);
static uint32_t aOp(int p, const OpDef& d, int o);
static int opsOf(int p) { return p == 9 ? OP_ALL : LAY_ALL; }
static const int LETTERS = 21;
// letter c of a name: groups of eight addresses, the first of each holding the letters' top bits
static uint32_t aLetter(int p, int e, int c) { return A(p == 10 ? 0x50 : 0x31, p == 10 ? e << 4 | 0x0A : p, c / 7 * 8 + 1 + c % 7); }

const char* Seqtrak::partName(int p) { return p >= 0 && p < NPARTS ? PARTS[p] : ""; }

Engine Seqtrak::engine(int p) const {
  if (p == 10) return E_SAMPLER;
  if (p == 9) return E_DX;
  if (p >= 7) return E_SYNTH;
  return cache_[p].type == 3 ? E_KIT : cache_[p].type == 2 ? E_SYNTH : E_DRUM;
}
static const PageDef* pagesOf(Engine e, int& n) {
  switch (e) {
    case E_DRUM: n = 3; return PG_DRUM;
    case E_KIT: n = 3; return PG_KIT;
    case E_SYNTH: n = 4; return PG_SYNTH;
    case E_DX: n = 5; return PG_SYNTH;
    default: n = 5; return PG_SMP;
  }
}
int Seqtrak::pageCount() const { int n; pagesOf(engine(sel_), n); return n; }
int Seqtrak::page() const { int n = pageCount(); return pageNow_[sel_] < n ? pageNow_[sel_] : 0; }
const PageDef& Seqtrak::pageDef() const { int n; return pagesOf(engine(sel_), n)[page()]; }
int Seqtrak::pageOf(Pid id, int p) const {
  int n; const PageDef* d = pagesOf(engine(p), n);
  if (id == P_PORTASW) id = P_PORTA;
  for (int i = 0; i < n; i++) for (int k = 0; k < 4; k++) if (d[i].pid[k] == id) return i;
  return -1;
}

bool Seqtrak::perElement(Pid id, int p) const {
  Engine e = engine(p);
  if (e != E_KIT && e != E_SAMPLER) return false;
  switch (id) {
    case P_PITCH: case P_PAN: case P_LEVEL: case P_ATTACK: case P_DECAY: case P_EQHI: case P_EQLO: case P_GATE: return true;
    case P_START: case P_END: case P_LOOP: case P_LOOPLEN:
    case P_PEGAL: case P_PEGAT: case P_PEGDL: case P_PEGDT: return e == E_SAMPLER;
    default: return false;
  }
}

uint32_t Seqtrak::addrOf(Pid id, int p, int* size) const {
  Engine e = engine(p);
  int sz = 1; uint32_t a = 0;
  if (perElement(id, p)) {
    uint32_t m = (uint32_t)element_[p] << 4 | p;
    switch (id) {
      case P_PITCH: a = A(0x41, m, 0x4F); break;
      case P_PAN: a = A(0x41, m, 0x0B); break;
      case P_LEVEL: a = A(0x41, m, 0x2E); break;
      case P_ATTACK: a = A(0x41, m, 0x33); break;
      case P_DECAY: a = A(0x41, m, cache_[p].v[P_GATE] > 0 ? 0x37 : 0x35); break;   // in Gate mode, the release
      case P_GATE: a = A(0x41, m, 0x08); break;
      case P_EQLO: a = A(0x42, m, 0x36); break;
      case P_EQHI: a = A(0x42, m, 0x39); break;
      case P_LOOP: a = A(0x50, m, 0x5F); break;
      case P_LOOPLEN: a = A(0x50, m, 0x60); sz = 4; break;
      case P_START: a = A(0x50, m, 0x66); sz = 4; break;
      case P_END: a = A(0x50, m, 0x6A); sz = 4; break;
      case P_PEGAT: a = A(0x41, m, 0x58); break;
      case P_PEGDT: a = A(0x41, m, 0x59); break;
      case P_PEGAL: a = A(0x41, m, 0x5E); sz = 2; break;
      case P_PEGDL: a = A(0x41, m, 0x60); sz = 2; break;
      default: break;
    }
  } else {
    switch (id) {
      case P_VOL: a = A(0x30, 0x50 | p, 0x00); break;
      case P_PAN: a = A(0x30, 0x50 | p, 0x01); break;
      case P_PITCH: if (e == E_DRUM) a = A(0x31, 0x10 | p, 0x1C); break;
      case P_MODE: a = A(0x31, 0x10 | p, 0x23); break;
      case P_ATTACK: a = A(0x31, 0x10 | p, e == E_DX ? 0x01 : 0x2C); break;
      case P_DECAY: a = A(0x31, 0x10 | p, e == E_DX ? 0x02 : e == E_SYNTH ? 0x00 : 0x2D); break;
      case P_CUTOFF: a = A(0x31, 0x30 | p, 0x03); sz = 2; break;
      case P_RESO: a = A(0x31, 0x30 | p, 0x05); sz = 2; break;
      case P_REVERB: a = A(0x31, 0x10 | p, 0x19); break;
      case P_DELAY: a = A(0x31, 0x10 | p, 0x1A); break;
      case P_EQLO: a = A(0x31, 0x10 | p, 0x48); break;
      case P_EQHI: a = A(0x31, 0x10 | p, 0x4D); break;
      case P_PORTASW: a = A(0x31, 0x10 | p, 0x1E); break;
      case P_PORTA: a = A(0x31, 0x10 | p, 0x1F); break;
      case P_ARP: a = A(0x31, 0x50 | p, 0x00); break;
      case P_ARPSPEED: a = A(0x31, 0x50 | p, 0x08); break;
      case P_ARPGATE: a = A(0x31, 0x50 | p, 0x14); sz = 2; break;
      case P_ALGO: if (e == E_DX) a = A(0x48, 0x09, 0x00); break;
      case P_MODAMT: a = A(0x31, 0x10 | p, 0x03); break;
      case P_MODFREQ: a = A(0x31, 0x10 | p, 0x04); break;
      case P_MODFB: a = A(0x31, 0x10 | p, 0x05); break;
      default: break;
    }
  }
  if (size) *size = sz;
  return a;
}

// ---------------------------------------------------------------- talking to the machine
bool Seqtrak::write(uint32_t a, int v, int size) {
  uint8_t f[] = {0xF0, 0x43, 0x10, 0x7F, 0x1C, 0x0C, (uint8_t)(a >> 16), (uint8_t)(a >> 8 & 0x7F), (uint8_t)(a & 0x7F), (uint8_t)(v & 0x7F), 0xF7, 0xF7};
  if (size == 2) { f[10] = f[9]; f[9] = v >> 7 & 0x7F; }
  return send_ && send_(f, 10 + size, ctx_);
}
bool Seqtrak::ask(uint32_t a) {
  int free = -1;
  for (int i = 0; i < 3; i++) {
    if (slot_[i].on && slot_[i].addr == a) return false;
    if (!slot_[i].on) free = i;
  }
  uint8_t f[] = {0xF0, 0x43, 0x30, 0x7F, 0x1C, 0x0C, (uint8_t)(a >> 16), (uint8_t)(a >> 8 & 0x7F), (uint8_t)(a & 0x7F), 0xF7};
  if (free < 0 || !send_ || !send_(f, sizeof f, ctx_)) return false;
  slot_[free].addr = a; slot_[free].at = now_; slot_[free].on = true;
  nReq_++;
  return true;
}
// Ask for something not known yet. Questions get lost now and then, so keep trying, but one that never
// answers must not hold up the rest: after ten tries it is only asked every five seconds.
bool Seqtrak::want(uint32_t a, uint32_t now) {
  int f = -1, old = 0;
  for (int i = 0; i < NTRIES; i++) {
    if (tries_[i].addr == a) { f = i; break; }
    if (tries_[i].at < tries_[old].at) old = i;
  }
  if (f < 0) { f = old; tries_[f].addr = a; tries_[f].n = 0; tries_[f].at = 0; }
  if (tries_[f].n && now - tries_[f].at < (tries_[f].n > 10 ? 5000u : 320u)) return false;
  if (!ask(a)) return false;
  tries_[f].at = now | 1;
  if (tries_[f].n < 250) tries_[f].n++;
  return true;
}

void Seqtrak::clearPart(int p, bool all) {
  Part& c = cache_[p];
  int32_t vol = c.v[P_VOL], pan = c.v[P_PAN];
  for (int i = 0; i < P_COUNT; i++) { c.v[i] = NEVER; c.heard[i] = 0; }
  c.dirty = false;
  if (bank_[bankOf(p)].part == p) clearOps(bank_[bankOf(p)]);
  c.got = 0; memset(c.spelled, 0, sizeof c.spelled); c.nameTries = 0;
  c.rawCut = c.rawRes = -1; c.ownCut = c.ownRes = false;
  if (all) { c.name[0] = 0; c.nameSrc = N_NONE; c.preset = -1; c.type = 0; pageNow_[p] = 0; pageReg_[p] = 0xFF; element_[p] = 0; }
  else { c.v[P_VOL] = vol; if (!perElement(P_PAN, p)) c.v[P_PAN] = pan; }
}

void Seqtrak::connected(uint32_t now) {
  for (int b = 0; b < NBANKS; b++) { memset(&bank_[b], 0, sizeof bank_[b]); bank_[b].part = b == 0 ? 9 : b < 3 ? 6 + b : -1; clearOps(bank_[b]); }
  for (int p = 0; p < NPARTS; p++) clearPart(p, true);
  memset(slot_, 0, sizeof slot_); memset(tries_, 0, sizeof tries_);
  memset(msb_, 0xFF, sizeof msb_); memset(lsb_, 0, sizeof lsb_);
  up_ = true; answered_ = false; playing_ = false; pageLive_ = false;
  padMode_ = 0; padHeard_ = false; mapTouch_ = 0; mapHidden_ = false; edit_ = menu_ = false; save_ = SV_NONE; rt_ = RT_NONE; mutePart_ = -1; smpMute_ = -1; opSent_ = now; selKnown_ = false; proj_ = -1; tempo_ = 0; touched_ = -1; hello_ = 0; helloAt_ = now + 500; holdUntil_ = 0; rereadPart_ = -1;
  nReq_ = nRep_ = 0; now_ = nextAsk_ = now;
  changed();
}
void Seqtrak::disconnected() { up_ = answered_ = playing_ = false; changed(); }

bool Seqtrak::askMissing(int p, uint32_t now, bool withPage) {
  Part& c = cache_[p];
  if (p < 7 && !c.type) return want(aType(p), now);
  if (withPage && pageReg_[p] == 0xFF && want(aPage(p), now)) return true;
  if (withPage) {
    const PageDef& d = pageDef();
    for (int k = 0; k < 4; k++) {
      Pid id = (Pid)d.pid[k];
      uint32_t a = addrOf(id, p, nullptr);
      if (id == P_DECAY && perElement(id, p) && c.v[P_GATE] == NEVER && want(addrOf(P_GATE, p, nullptr), now)) return true;
      if (a && c.v[id] == NEVER && want(a, now)) return true;
      if (id == P_PORTA && c.v[P_PORTASW] == NEVER && want(addrOf(P_PORTASW, p, nullptr), now)) return true;
    }
  }
  if (c.v[P_VOL] == NEVER && want(addrOf(P_VOL, p, nullptr), now)) return true;
  if (c.nameSrc >= N_SPELLED) return false;
  if (p != 10 && want(aName(p), now)) { if (c.nameTries < 255) c.nameTries++; return true; }
  // The whole name is a long message in several packets. If it does not get through, use short ones: the sound's
  // number, which gives a factory name at once, and the name letter by letter, which is right for any sound.
  if (p != 10 && c.nameTries < 2) return false;
  if (p != 10 && !c.nameSrc && want(aNumber(p), now)) return true;
  if (withPage)
    for (int i = 0; i < LETTERS; i++)
      if (!(c.got >> i & 1) && want(aLetter(p, element_[p], i), now)) return true;
  return false;
}

void Seqtrak::run(uint32_t now) {
  now_ = now;
  if (!up_ || !send_) return;
  takeBank();
  for (int i = 0; i < 3; i++) if (slot_[i].on && now - slot_[i].at > 300) slot_[i].on = false;

  if (!answered_) {
    // Ask first. Only if there is no answer, switch on "send SysEx over Bluetooth" and ask again.
    if ((int32_t)(now - helloAt_) >= 0) {
      if (hello_ >= 2) write(A_BTSX, 1);
      for (int i = 0; i < 3; i++) slot_[i].on = false;
      ask(A_TEMPO);
      hello_++;
      helloAt_ = now + 600;
    }
    return;
  }
  if (runRetype(now) || runSave(now) || runEdit(now)) return;
  if ((int32_t)(now - nextAsk_) < 0 || (int32_t)(now - holdUntil_) < 0) return;
  nextAsk_ = now + 15;

  if (rereadPart_ >= 0 && (int32_t)(now - rereadAt_) >= 0) {   // a second look after a sound has loaded
    Part& c = cache_[rereadPart_];
    for (int i = 0; i < P_COUNT; i++) if (i != P_VOL && now - c.heard[i] > 1500) c.v[i] = NEVER;
    rereadPart_ = -1;
  }
  if (hello_ < 100) {                                          // are knob messages sent over Bluetooth?
    if (want(A_BTCC, now)) return;
  }
  if (!selKnown_ && want(A_PART, now)) return;
  if (mutePart_ != sel_) { mutePart_ = sel_; if (mute_ > 0) changed(); mute_ = -1; }   // it may have changed since that track was last shown
  if (mute_ < 0 && want(aMute(sel_), now)) return;
  if (sel_ == 10 && smpMute_ < 0 && want(A_SMPMUTE, now)) return;
  if ((int32_t)(now - muteAsk_) >= 0) {                        // the SEQTRAK does not announce a mute
    if (ask(sel_ == 10 && muteTurn_ ? A_SMPMUTE : aMute(sel_))) { muteAsk_ = now + 400; muteTurn_ = !muteTurn_; return; }
  }
  if ((int32_t)(now - padAsk_) >= 0) { padAsk_ = now + (padHeard_ ? 160 : 1000); ask(A_PADS); return; }   // a held key must be seen soon
  Bank& bk = cur();
  const OpSet& set = setOf(sel_, all());
  if (editing())                                              // first what is on screen
    for (int k = 0; k < opPageDef().n; k++) {
      int i = opPageDef().set[k];
      OpVal& o = bk.v[bk.op][i];
      uint32_t oa = aOp(sel_, set.def[i], bk.op);
      if (o.v < 0 && want(oa, now)) return;
      if (o.st == O_SENDING && !o.pending && now - o.at > 120 && want(oa, now)) return;   // did it take the value?
    }
  if (askMissing(sel_, now, true)) return;
  if (editing()) {                                            // then the rest: the drawings need them, and UNDO
    for (int i = 0; i < set.n; i++) if (bk.v[bk.op][i].v < 0 && want(aOp(sel_, set.def[i], bk.op), now)) return;
    for (int o = layers() ? NLAYERS - 1 : OP_ALL; o >= 0; o--) {   // of a layer that is not on screen only its level
      const OpSet& q = setOf(sel_, o == opAll());
      for (int i = 0; i < (layers() ? Y_LEVEL + 1 : q.n); i++) if (bk.v[o][i].v < 0 && want(aOp(sel_, q.def[i], o), now)) return;
    }
  }

  // Everything on screen is known: keep checking it, since not every change is announced.
  nextAsk_ = now + 45;
  const PageDef& d = pageDef();
  spare_ = !spare_;
  if (spare_) {                                                // half the time: the other tracks, before they are chosen
    for (int i = 0; i < NPARTS; i++) {
      idlePart_ = (idlePart_ + 1) % NPARTS;
      if (idlePart_ != sel_ && askMissing(idlePart_, now, false)) { nextAsk_ = now + 25; return; }
    }
  }
  int t = turn_++ % 16;
  Engine e = engine(sel_);
  if (t % 2 == 0) { ask(aPage(sel_)); return; }
  if (t % 4 == 1 && editing()) { const OpPage& g = opPageDef(); ask(aOp(sel_, opDef(g.set[opTurn_++ % g.n]), op())); return; }
  if (t % 4 == 1) {
    Pid id = (Pid)d.pid[turn_ / 4 % 4];
    uint32_t a = addrOf(id, sel_, nullptr);
    if (id == P_PORTA && turn_ / 16 % 2) a = addrOf(P_PORTASW, sel_, nullptr);
    if (a) { ask(a); return; }
  }
  if (t == 3) { ask(A_PART); return; }
  if (t == 7) { ask(addrOf(P_VOL, sel_, nullptr)); return; }
  if (t == 11 && (e == E_KIT || e == E_SAMPLER)) { ask(e == E_KIT ? aKitEl(sel_) : A_SMPEL); return; }
  if (t == 11) { ask(aName(sel_)); return; }
  if (t == 15 && turn_ / 16 % 3 == 0) { ask(A_PROJ); return; }
  if (t == 15 && turn_ / 16 % 3 == 1) { ask(A_TEMPO); return; }
  if (t == 15 && turn_ / 16 % 3 == 2) { ask(A_PLAY); return; }
}

// ---------------------------------------------------------------- what comes in
void Seqtrak::set(Pid id, int p, int v) {
  if (cache_[p].v[id] == v) return;
  cache_[p].v[id] = v;
  if (p == sel_) changed();
}
void Seqtrak::learnKnob(Pid id, int p, int v) {
  cache_[p].heard[id] = now_ | 1;
  if (id == P_CUTOFF) cache_[p].ownCut = true;
  if (id == P_RESO) cache_[p].ownRes = true;
  set(id, p, v);
}
void Seqtrak::setPage(int p, int pg, bool fromMachine) {
  if (pg < 0 || pg > 5) return;
  if (fromMachine) {
    if (pageReg_[p] == pg) return;
    if (pageReg_[p] != 0xFF) pageLive_ = true;
    pageReg_[p] = pg;
  }
  if (pageNow_[p] != pg) { pageNow_[p] = pg; if (p == sel_) changed(); }
}
void Seqtrak::turnPage(int dir) {
  int n = pageCount();
  pageNow_[sel_] = (page() + dir + n) % n;
  changed();
}

// Control Change, sent by the machine for each knob step. Data List: Control Change.
void Seqtrak::cc(int ch, uint8_t n, uint8_t v) {
  if (n == 0) { msb_[ch] = v; return; }
  if (n == 32) { lsb_[ch] = v; return; }
  if (ch >= NPARTS) return;
  int p = ch; Pid id; int x = v;
  switch (n) {
    case 7: id = P_VOL; break;
    case 10: id = P_PAN; x = v - 64; break;
    case 25: id = P_PITCH; x = v - 64; break;
    case 26: id = P_MODE; break;
    case 73: id = P_ATTACK; x = v - 64; break;
    case 75: id = P_DECAY; x = v - 64; break;
    case 74: id = P_CUTOFF; x = v - 64; break;
    case 71: id = P_RESO; break;
    case 91: id = P_REVERB; break;
    case 94: id = P_DELAY; break;
    case 20: id = P_EQHI; x = (v - 64) * 5; break;
    case 21: id = P_EQLO; x = (v - 64) * 5; break;
    case 5: id = P_PORTA; break;
    case 65: id = P_PORTASW; break;
    case 27: id = P_ARP; break;
    case 28: id = P_ARPGATE; x = (v * 200 + 63) / 127; break;
    case 29: id = P_ARPSPEED; break;
    case 116: id = P_ALGO; break;
    case 117: id = P_MODAMT; x = v - 64; break;
    case 118: id = P_MODFREQ; x = v - 64; break;
    case 119: id = P_MODFB; x = v - 64; break;
    default: return;
  }
  bool fresh = cache_[p].v[id] != x;
  if (fresh && (cache_[p].v[id] != NEVER || now_ - cache_[p].soundAt > 1500) && id != P_VOL && id != P_PAN && !cache_[p].dirty) { cache_[p].dirty = true; changed(); }
  if ((id == P_ALGO || id == P_ATTACK) && canBank(p)) opReply(addrOf(id, p, nullptr), v, 0, true);   // the editor shows these too
  if (perElement(id, p)) cache_[p].v[id] = NEVER;     // this is one sound's own value: read it back instead
  else learnKnob(id, p, x);
  if (p != sel_) return;
  int pg = pageOf(id, p);
  if (fresh || touched_ == id) { touched_ = id == P_PORTASW ? P_PORTA : id; touchedAt_ = now_; changed(); }
  if (pg >= 0 && !pageLive_) setPage(p, pg, false);
}

void Seqtrak::soundChanged(int p, int preset, const char* name, bool byKnob) {
  if (byKnob) learnJump(p, cache_[p].preset, preset);
  clearPart(p, false);
  cache_[p].soundAt = now_ | 1;
  cache_[p].preset = preset;
  strncpy(cache_[p].name, name ? name : "", sizeof cache_[p].name - 1);
  cache_[p].nameSrc = name ? N_FULL : N_NONE;
  memset(tries_, 0, sizeof tries_);
  holdUntil_ = now_ + 150;                            // let it load, then read; and once more a little later
  rereadPart_ = p; rereadAt_ = now_ + 1100;
  if (p == sel_) changed();
  if (p == sel_ && byKnob) { touched_ = P_SOUND; touchedAt_ = now_; if (!pageLive_) setPage(p, 0, false); }
}

// ---------------------------------------------------------------- editing the DX operators and the synth layers
static const char* const T_ONOFF[] = {"Off", "On"};
static const char* const T_MODE[] = {"Ratio", "Fixed"};
static const char* const T_FB[] = {"Saw", "Square"};
static const char* const T_CURVE[] = {"-Lin", "-Exp", "+Exp", "+Lin"};
static const char* const T_WAVE[] = {"Sine", "Tri", "Saw up", "Saw dn", "Square", "S&H 8", "S&H"};
static const char* const T_ALGO[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"};
static const char* const T_FTYPE[] = {"LP 24D", "LP 24A", "LP 18", "LP 18s", "LP+HP12", "LP6+HP", "HP 24D", "HP 12", "BP 12D", 0, "BP wide",
                                      "BP 6", "BE 12", "BE 6", "2x LP", "2x HP", "2x BP", "2x BE", 0, "LP+BP", 0, "Off"};
static const char* const T_XA[] = {"Always", "Legato", "Key off", "Cycle", "Random"};
static const char* const T_EQ[] = {"2 band", "Param.", "+6 dB", "+12 dB", "+18 dB", "Off"};
static const char* const T_LSHAPE[] = {"Saw", "Tri", "Square"};
static const char* const T_RANGE[] = {"Normal", "Wide"};
static const char* const T_SWAVE[] = {"Tri", "Tri+", "Saw up", "Saw dn", "Sq 1/4", "Sq 1/3", "Square", "Sq 2/3", "Sq 3/4", "Trapez", "S&H 1", "S&H 2"};
static const char* const T_TEMPO[] = {"1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/1T", "1/2.", "4/4", "5/4", "6/4", "7/4",
                                      "8/4", "16/4", "32/4", "64/4"};
static const char* const T_RESET[] = {"Off", "Each", "First"};
static const char* const T_DEST[] = {"Level", "Pitch", "Cutoff", "Reso", "Pan"};
static const char* const T_SRC[] = {"Preset", "User"};
// Data List: Sound DX / Operator and Sound DX / Common. In the order of S_* and G_*.
static const OpDef OPS[NOPDEFS] = {
  {"ON/OFF", 0x49, 0x00, 1, 0, 1, 0, T_ONOFF, F_NUM},
  {"RATE 1", 0x49, 0x02, 1, 0, 127, 0, 0, F_NUM}, {"RATE 2", 0x49, 0x03, 1, 0, 127, 0, 0, F_NUM}, {"RATE 3", 0x49, 0x04, 1, 0, 127, 0, 0, F_NUM}, {"RATE 4", 0x49, 0x05, 1, 0, 127, 0, 0, F_NUM},
  {"LEVEL 1", 0x49, 0x06, 1, 0, 127, 0, 0, F_NUM}, {"LEVEL 2", 0x49, 0x07, 1, 0, 127, 0, 0, F_NUM}, {"LEVEL 3", 0x49, 0x08, 1, 0, 127, 0, 0, F_NUM}, {"LEVEL 4", 0x49, 0x09, 1, 0, 127, 0, 0, F_NUM},
  {"RATE", 0x49, 0x0A, 1, 0, 127, 0, 0, F_NUM}, {"LEFT", 0x49, 0x0C, 1, 0, 127, 0, 0, F_NUM}, {"RIGHT", 0x49, 0x0D, 1, 0, 127, 0, 0, F_NUM}, {"L CURVE", 0x49, 0x0E, 1, 0, 3, 0, T_CURVE, F_NUM}, {"R CURVE", 0x49, 0x0F, 1, 0, 3, 0, T_CURVE, F_NUM},
  {"LFO AMP", 0x49, 0x11, 1, 0, 127, 0, 0, F_NUM}, {"VELOC.", 0x49, 0x12, 1, 0, 127, 0, 0, F_NUM}, {"LEVEL", 0x49, 0x13, 1, 0, 127, 0, 0, F_NUM}, {"FEEDBK", 0x49, 0x14, 1, 0, 127, 0, 0, F_NUM}, {"FB TYPE", 0x49, 0x15, 1, 0, 1, 0, T_FB, F_NUM},
  {"LFO PIT.", 0x49, 0x17, 1, 0, 1, 0, T_ONOFF, F_NUM}, {"PITCH EG", 0x49, 0x18, 1, 0, 1, 0, T_ONOFF, F_NUM},
  {"MODE", 0x49, 0x19, 1, 0, 1, 0, T_MODE, F_NUM}, {"COARSE", 0x49, 0x1A, 1, 0, 31, 0, 0, F_NUM}, {"FINE", 0x49, 0x1B, 1, 0, 99, 0, 0, F_NUM}, {"DETUNE", 0x49, 0x1C, 1, 0, 127, 64, 0, F_NUM}};
static const OpDef GEN[NGDEFS] = {
  {"ALGORITHM", 0x48, 0x00, 1, 0, 11, 0, T_ALGO, F_NUM}, {"PITCH BEND", 0x48, 0x02, 1, 40, 88, 64, 0, F_NUM},
  {"WAVE", 0x48, 0x04, 1, 0, 6, 0, T_WAVE, F_NUM}, {"SPEED", 0x48, 0x05, 1, 0, 127, 0, 0, F_NUM}, {"DELAY", 0x48, 0x06, 1, 0, 127, 0, 0, F_NUM}, {"PITCH", 0x48, 0x07, 1, 0, 127, 0, 0, F_NUM},
  {"RATE 1", 0x48, 0x0A, 1, 0, 127, 0, 0, F_NUM}, {"RATE 2", 0x48, 0x0B, 1, 0, 127, 0, 0, F_NUM}, {"RATE 3", 0x48, 0x0C, 1, 0, 127, 0, 0, F_NUM}, {"RATE 4", 0x48, 0x0D, 1, 0, 127, 0, 0, F_NUM},
  {"LEVEL 1", 0x48, 0x0E, 1, 16, 112, 64, 0, F_NUM}, {"LEVEL 2", 0x48, 0x0F, 1, 16, 112, 64, 0, F_NUM}, {"LEVEL 3", 0x48, 0x10, 1, 16, 112, 64, 0, F_NUM}, {"LEVEL 4", 0x48, 0x11, 1, 16, 112, 64, 0, F_NUM}};
static const OpPage OP_PAGES[6] = {
  {"Level", PIC_ALGO, 4, {S_LEVEL, S_FB, S_VEL, S_AMD}},
  {"Pitch", PIC_RATIO, 4, {S_MODE, S_COARSE, S_FINE, S_DETUNE}},
  {"Env rates", PIC_ENV, 4, {S_R1, S_R2, S_R3, S_R4}},
  {"Env levels", PIC_ENV, 4, {S_L1, S_L2, S_L3, S_L4}},
  {"Keyboard", PIC_KEYS, 5, {S_KLD, S_KLC, S_KRD, S_KRC, S_KRATE}},
  {"Switches", PIC_ALGO, 4, {S_ON, S_FBT, S_PMD, S_PEG}}};
static const OpPage GEN_PAGES[4] = {
  {"Algorithm", PIC_ALGO, 2, {G_ALGO, G_BEND}},
  {"LFO", PIC_LFO, 4, {G_WAVE, G_SPEED, G_DELAY, G_DEPTH}},
  {"P.Env rates", PIC_PEG, 4, {G_R1, G_R2, G_R3, G_R4}},
  {"P.Env levels", PIC_PEG, 4, {G_L1, G_L2, G_L3, G_L4}}};
// Data List: Sound Drum/Synth/SAMPLER, and Sound Common. In the order of Y_* and Z_*.
static const OpDef LAY[] = {
  {"ON/OFF", 0x41, 0x00, 1, 0, 1, 0, T_ONOFF, F_NUM}, {"LEVEL", 0x41, 0x2E, 1, 0, 127, 0, 0, F_NUM}, {"PAN", 0x41, 0x0B, 1, 1, 127, 64, 0, F_NUM}, {"VELOC.", 0x41, 0x2F, 1, 0, 127, 64, 0, F_NUM},
  {"SOURCE", 0x41, 0x01, 1, 0, 1, 0, T_SRC, F_NUM}, {"WAVE", 0x41, 0x03, 2, 1, NWAVES, 0, 0, F_NUM}, {"PLAYS", 0x41, 0x0F, 1, 0, 4, 0, T_XA, F_NUM}, {"DELAY", 0x41, 0x15, 1, 0, 127, 0, 0, F_NUM}, {"RND PAN", 0x41, 0x0C, 1, 0, 127, 0, 0, F_NUM},
  {"SEMI", 0x41, 0x4F, 1, 40, 88, 64, 0, F_NUM}, {"FINE", 0x41, 0x50, 1, 0, 127, 64, 0, F_NUM}, {"BY KEY", 0x41, 0x54, 1, 0, 127, 0, 0, F_PCT}, {"RANDOM", 0x41, 0x53, 1, 0, 127, 0, 0, F_NUM}, {"VELOC.", 0x41, 0x51, 1, 0, 127, 64, 0, F_NUM},
  {"TYPE", 0x42, 0x00, 1, 0, 21, 0, T_FTYPE, F_NUM}, {"CUTOFF", 0x42, 0x01, 2, 0, 255, 0, 0, F_NUM}, {"RESO", 0x42, 0x05, 1, 0, 127, 0, 0, F_NUM}, {"ENV", 0x42, 0x1D, 1, 0, 127, 64, 0, F_NUM}, {"VELOC.", 0x42, 0x03, 1, 0, 127, 64, 0, F_NUM},
  {"HP CUTOFF", 0x42, 0x07, 2, 0, 255, 0, 0, F_NUM}, {"GAIN", 0x42, 0x0C, 2, 0, 255, 0, 0, F_NUM}, {"BY KEY", 0x42, 0x30, 1, 0, 127, 0, 0, F_PCT},
  {"HOLD", 0x42, 0x0E, 1, 0, 127, 0, 0, F_NUM}, {"ATTACK", 0x42, 0x0F, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 1", 0x42, 0x10, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 2", 0x42, 0x11, 1, 0, 127, 0, 0, F_NUM}, {"RELEASE", 0x42, 0x12, 1, 0, 127, 0, 0, F_NUM},
  {"HOLD", 0x42, 0x13, 2, 0, 255, 128, 0, F_NUM}, {"ATTACK", 0x42, 0x15, 2, 0, 255, 128, 0, F_NUM}, {"DECAY 1", 0x42, 0x17, 2, 0, 255, 128, 0, F_NUM}, {"DECAY 2", 0x42, 0x19, 2, 0, 255, 128, 0, F_NUM}, {"RELEASE", 0x42, 0x1B, 2, 0, 255, 128, 0, F_NUM},
  {"ATTACK", 0x41, 0x33, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 1", 0x41, 0x34, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 2", 0x41, 0x35, 1, 0, 127, 0, 0, F_NUM}, {"RELEASE", 0x41, 0x37, 1, 0, 127, 0, 0, F_NUM},
  {"START", 0x41, 0x38, 1, 0, 127, 0, 0, F_NUM}, {"ATTACK", 0x41, 0x39, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 1", 0x41, 0x3A, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 2", 0x41, 0x3B, 1, 0, 127, 0, 0, F_NUM},
  {"WAVE", 0x42, 0x3A, 1, 0, 2, 0, T_LSHAPE, F_NUM}, {"SPEED", 0x42, 0x3D, 1, 0, 63, 0, 0, F_NUM}, {"KEY SYNC", 0x42, 0x3B, 1, 0, 1, 0, T_ONOFF, F_NUM}, {"RANGE", 0x41, 0x26, 1, 0, 1, 0, T_RANGE, F_NUM}, {"WIDE SPD", 0x41, 0x27, 2, 0, 415, 0, 0, F_NUM},
  {"PITCH", 0x42, 0x3F, 1, 0, 127, 0, 0, F_NUM}, {"FILTER", 0x42, 0x40, 1, 0, 127, 0, 0, F_NUM}, {"LEVEL", 0x42, 0x3E, 1, 0, 127, 0, 0, F_NUM}, {"DELAY", 0x42, 0x3C, 1, 0, 127, 0, 0, F_NUM}, {"FADE IN", 0x42, 0x41, 1, 0, 127, 0, 0, F_NUM},
  {"HOLD", 0x41, 0x57, 1, 0, 127, 0, 0, F_NUM}, {"ATTACK", 0x41, 0x58, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 1", 0x41, 0x59, 1, 0, 127, 0, 0, F_NUM}, {"DECAY 2", 0x41, 0x5A, 1, 0, 127, 0, 0, F_NUM}, {"RELEASE", 0x41, 0x5B, 1, 0, 127, 0, 0, F_NUM}, {"DEPTH", 0x41, 0x66, 1, 0, 127, 64, 0, F_NUM},
  {"HOLD", 0x41, 0x5C, 2, 0, 255, 128, 0, F_NUM}, {"ATTACK", 0x41, 0x5E, 2, 0, 255, 128, 0, F_NUM}, {"DECAY 1", 0x41, 0x60, 2, 0, 255, 128, 0, F_NUM}, {"DECAY 2", 0x41, 0x62, 2, 0, 255, 128, 0, F_NUM}, {"RELEASE", 0x41, 0x64, 2, 0, 255, 128, 0, F_NUM},
  {"TYPE", 0x42, 0x32, 1, 0, 5, 0, T_EQ, F_NUM}, {"WIDTH Q", 0x42, 0x33, 1, 0, 31, 0, 0, F_NUM}, {"FREQ 1", 0x42, 0x34, 2, 46, 251, 0, 0, F_HZ}, {"GAIN 1", 0x42, 0x36, 1, 32, 96, 64, 0, F_DB}, {"FREQ 2", 0x42, 0x37, 2, 131, 241, 0, 0, F_HZ}, {"GAIN 2", 0x42, 0x39, 1, 32, 96, 64, 0, F_DB},
  {"LOW KEY", 0x41, 0x10, 1, 0, 127, 0, 0, F_NOTE}, {"HIGH KEY", 0x41, 0x11, 1, 0, 127, 0, 0, F_NOTE}, {"LOW VEL.", 0x41, 0x12, 1, 1, 127, 0, 0, F_NUM}, {"HIGH VEL.", 0x41, 0x13, 1, 1, 127, 0, 0, F_NUM}};
static const OpDef WHOLE[] = {
  {"WAVE", 0x31, 0x01, 1, 0, 11, 0, T_SWAVE, F_NUM}, {"SPEED", 0x31, 0x02, 1, 0, 63, 0, 0, F_NUM}, {"SYNC", 0x31, 0x04, 1, 0, 1, 0, T_ONOFF, F_NUM}, {"TEMPO", 0x31, 0x03, 1, 5, 24, 0, T_TEMPO, F_NUM},
  {"DELAY", 0x31, 0x05, 1, 0, 127, 0, 0, F_NUM}, {"FADE IN", 0x31, 0x06, 1, 0, 127, 0, 0, F_NUM}, {"RESTART", 0x31, 0x09, 1, 0, 2, 0, T_RESET, F_NUM},
  {"MOVES 1", 0x31, 0x0B, 1, 64, 68, 0, T_DEST, F_NUM}, {"DEPTH 1", 0x31, 0x0C, 1, 0, 127, 0, 0, F_NUM}, {"MOVES 2", 0x31, 0x0E, 1, 64, 68, 0, T_DEST, F_NUM}, {"DEPTH 2", 0x31, 0x0F, 1, 0, 127, 0, 0, F_NUM},
  {"MOVES 3", 0x31, 0x11, 1, 64, 68, 0, T_DEST, F_NUM}, {"DEPTH 3", 0x31, 0x12, 1, 0, 127, 0, 0, F_NUM},
  {"ATTACK", 0x31, 0x2C | 0x80, 1, 0, 127, 64, 0, F_NUM}, {"DECAY", 0x31, 0x2D | 0x80, 1, 0, 127, 64, 0, F_NUM}, {"SUSTAIN", 0x31, 0x2E | 0x80, 1, 0, 127, 64, 0, F_NUM}, {"RELEASE", 0x31, 0x2F | 0x80, 1, 0, 127, 64, 0, F_NUM},
  {"ATTACK", 0x31, 0x30 | 0x80, 1, 0, 127, 64, 0, F_NUM}, {"DECAY", 0x31, 0x31 | 0x80, 1, 0, 127, 64, 0, F_NUM}, {"SUSTAIN", 0x31, 0x32 | 0x80, 1, 0, 127, 64, 0, F_NUM}, {"RELEASE", 0x31, 0x33 | 0x80, 1, 0, 127, 64, 0, F_NUM}, {"DEPTH", 0x31, 0x34 | 0x80, 1, 0, 127, 64, 0, F_NUM}};
static const OpPage LAY_PAGES[] = {
  {"Layer", PIC_MIX, 4, {Y_ON, Y_LEVEL, Y_PAN, Y_LVEL}},
  {"Wave", PIC_WAVE, 4, {Y_WAVE, Y_XA, Y_WAIT, Y_RPAN}},
  {"Tuning", PIC_TUNE, 5, {Y_COARSE, Y_FINE, Y_PKEY, Y_RPITCH, Y_PVEL}},
  {"Filter", PIC_FILT, 5, {Y_FTYPE, Y_CUT, Y_RES, Y_FDEPTH, Y_FVEL}},
  {"Filter 2", PIC_FILT, 3, {Y_HPF, Y_GAIN, Y_FKEY}},
  {"Amp times", PIC_AEG, 4, {Y_AT1, Y_AT2, Y_AT3, Y_AT4}},
  {"Amp levels", PIC_AEG, 4, {Y_AL0, Y_AL1, Y_AL2, Y_AL3}},
  {"Filt. times", PIC_FEG, 5, {Y_FT0, Y_FT1, Y_FT2, Y_FT3, Y_FT4}},
  {"Filt. levels", PIC_FEG, 5, {Y_FL0, Y_FL1, Y_FL2, Y_FL3, Y_FL4}},
  {"Layer LFO", PIC_ELFO, 5, {Y_LWAVE, Y_LSPEED, Y_LSYNC, Y_LRANGE, Y_LEXT}},
  {"LFO depth", PIC_ELFO, 5, {Y_LPITCH, Y_LFILT, Y_LAMP, Y_LDELAY, Y_LFADE}},
  {"Pitch times", PIC_PEGS, 6, {Y_PT0, Y_PT1, Y_PT2, Y_PT3, Y_PT4, Y_PDEPTH}},
  {"Pitch levels", PIC_PEGS, 5, {Y_PL0, Y_PL1, Y_PL2, Y_PL3, Y_PL4}},
  {"EQ", PIC_EQ, 6, {Y_EQT, Y_EQQ, Y_EF1, Y_EG1, Y_EF2, Y_EG2}},
  {"Range", PIC_RANGE, 4, {Y_KLO, Y_KHI, Y_VLO, Y_VHI}}};
static const OpPage WHOLE_PAGES[] = {
  {"Amp env.", PIC_ALL, 4, {Z_AA, Z_AD, Z_AS, Z_AR}},
  {"Filter env.", PIC_ALL, 5, {Z_FA, Z_FD, Z_FS, Z_FR, Z_FE}},
  {"Sound LFO", PIC_SLFO, 4, {Z_WAVE, Z_SPEED, Z_SYNC, Z_TEMPO}},
  {"LFO start", PIC_SLFO, 3, {Z_DELAY, Z_FADE, Z_RESET}},
  {"LFO moves", PIC_SLFO, 6, {Z_T1, Z_D1, Z_T2, Z_D2, Z_T3, Z_D3}}};
template <class T, int N> static constexpr int count(const T (&)[N]) { return N; }
static_assert(count(LAY) == NYDEFS && count(WHOLE) == NZDEFS && count(OPS) == NOPDEFS && count(GEN) == NGDEFS, "tables out of step");
static const OpSet SETS[4] = {{OPS, NOPDEFS, OP_PAGES, count(OP_PAGES)}, {GEN, NGDEFS, GEN_PAGES, count(GEN_PAGES)},
                              {LAY, NYDEFS, LAY_PAGES, count(LAY_PAGES)}, {WHOLE, NZDEFS, WHOLE_PAGES, count(WHOLE_PAGES)}};
static const OpSet& setOf(int part, bool all) { return SETS[(part == 9 ? 0 : 2) + all]; }
static uint32_t aOp(int p, const OpDef& d, int o) {
  if (d.ah == 0x31) return A(0x31, (d.al & 0x80 ? 0x10 : 0x40) | p, d.al & 0x7F);
  return A(d.ah, d.ah == 0x48 ? p : o << 4 | p, d.al);
}
int Seqtrak::opPages() const { return setOf(sel_, all()).pages; }
const OpPage& Seqtrak::opPageAt(int i) const { return setOf(sel_, all()).page[i]; }
int Seqtrak::opDefs() const { return setOf(sel_, all()).n; }
const OpDef& Seqtrak::opDef(int i) const { return setOf(sel_, all()).def[i]; }

void Seqtrak::clearOps(Bank& k) {
  for (int o = 0; o < MAXOPS; o++) for (int i = 0; i < MAXDEFS; i++) { OpVal& x = k.v[o][i]; x.orig = x.v = -1; x.at = 0; x.st = O_READ; x.tries = 0; x.pending = 0; }
}
void Seqtrak::keepOps(Bank& k) {                             // from here on, UNDO comes back to the values of this moment
  for (int o = 0; o < MAXOPS; o++) for (int i = 0; i < MAXDEFS; i++) k.v[o][i].orig = k.v[o][i].v;
}
bool Seqtrak::canBank(int p) const { return bank_[bankOf(p)].part == p && (engine(p) == E_DX || engine(p) == E_SYNTH); }
void Seqtrak::takeBank() {                                   // the drum tracks share one
  Bank& k = bank_[3];
  if (sel_ >= 7 || engine(sel_) != E_SYNTH || k.part == sel_) return;
  if (k.part >= 0 && opsChanged(k)) cache_[k.part].dirty = true;
  clearOps(k); k.part = sel_; changed();
}
void Seqtrak::toggleEdit() {
  if (!canEdit()) return;
  edit_ = !edit_; menu_ = false;
  takeBank();
  if (edit_) {
    if (opsChanged(cur())) cache_[sel_].dirty = true;
    keepOps(cur());
  }
  changed();
}
const char* Seqtrak::waveName(const char** category) const {
  int src = opValue(Y_SRC), n = opValue(Y_WAVE);
  *category = "";
  if (src == NEVER || n == NEVER) return "...";
  if (src) { *category = "Sample from the SEQTRAK app"; return "User wave"; }
  if (n < 1 || n > NWAVES) return "?";
  *category = WAVE_CATS[WAVES[n - 1].cat];
  return WAVES[n - 1].name;
}
void Seqtrak::opText(int i, char* out, size_t cap) const {
  static const char* const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  int v = opValue(i);
  const OpDef& d = opDef(i);
  if (v == NEVER) snprintf(out, cap, "--");
  else if (d.names) snprintf(out, cap, "%s", v < d.lo ? "Effect" : v > d.hi ? "User" : d.names[v - d.lo] ? d.names[v - d.lo] : "?");
  else if (d.fmt == F_PCT) snprintf(out, cap, "%d%%", (v - 64) * 200 / 64);
  else if (d.fmt == F_NOTE) snprintf(out, cap, "%s%d", NOTE[v % 12], v / 12 - 2);
  else if (d.fmt == F_HZ) { int h = EQ_HZ[v & 255]; if (h < 1000) snprintf(out, cap, "%d", h); else snprintf(out, cap, "%d.%dk", (h + 50) / 1000, (h + 50) % 1000 / 100); }
  else if (d.fmt == F_DB) { int t = (v - 64) * 120 / 32; snprintf(out, cap, "%s%d.%d", t < 0 ? "-" : t > 0 ? "+" : "", abs(t) / 10, abs(t) % 10); }
  else if (d.zero) snprintf(out, cap, v == d.zero ? "0" : "%+d", v - d.zero);
  else snprintf(out, cap, "%d", v);
}
void Seqtrak::setOp(int i, int v) {
  OpVal& o = cur().v[op()][i];
  if (o.v < 0) return;                                       // never change what has not been read: UNDO could not restore it
  if (layers() && !all() && i == Y_WAVE && opValue(Y_SRC) != 0) return;   // a user's own sample: leave it be
  const OpDef& d = opDef(i);
  if (v < d.lo) v = d.lo;
  if (v > d.hi) v = d.hi;
  while (d.names && !d.names[v - d.lo]) v += v < o.v ? -1 : 1;   // numbers without a meaning; never the first or last
  if (v == o.v) return;
  o.v = v; o.pending = true; o.st = O_SENDING; o.tries = 0;
  changed();
}
bool Seqtrak::opsChanged(const Bank& k) const {
  for (int o = 0; o < MAXOPS; o++) for (int i = 0; i < MAXDEFS; i++) if (k.v[o][i].v != k.v[o][i].orig) return true;
  return false;
}
bool Seqtrak::canUndo() const { return editing() && opsChanged(cur()); }
void Seqtrak::undo() {
  if (!canUndo()) return;
  for (int o = 0; o < MAXOPS; o++) for (int i = 0; i < MAXDEFS; i++) {
    OpVal& x = cur().v[o][i];
    if (x.v != x.orig) { x.v = x.orig; x.pending = true; x.st = O_SENDING; x.tries = 0; }
  }
  changed();
}
bool Seqtrak::runEdit(uint32_t now) {                        // at most one change every 30 ms, always the newest value
  if (now - opSent_ < 30) return false;
  for (int n = 0; n < NBANKS; n++) {
    Bank& k = bank_[(bankOf(sel_) + n) % NBANKS];
    if (k.part < 0 || !canBank(k.part)) continue;
    int ops = opsOf(k.part);
    for (int m = 0; m <= ops; m++) {
      int o = (k.op + m) % (ops + 1);
      const OpSet& set = setOf(k.part, o == ops);
      for (int i = 0; i < set.n; i++) {
        OpVal& x = k.v[o][i];
        if (x.st != O_SENDING) continue;
        uint32_t a = aOp(k.part, set.def[i], o);
        if (!x.pending) {                                    // an answer for what is no longer on screen is still needed
          if (now - x.at > 120 && want(a, now)) return true;
          continue;
        }
        if (!write(a, x.v, set.def[i].size)) return false;
        x.pending = false; x.at = opSent_ = now;
        for (int t = 0; t < NTRIES; t++) if (tries_[t].addr == a) tries_[t].n = 0;
        return true;
      }
    }
  }
  return false;
}
void Seqtrak::opReply(uint32_t a, int v, uint32_t asked, bool knob) {
  int p = a >> 8 & 15, ops = opsOf(p), o = a >> 12 & 7;
  bool whole = (a >> 16) == 0x31 || (a >> 16) == 0x48;
  if (whole) o = ops;
  const OpSet& set = setOf(p, whole);
  int i = 0;
  while (i < set.n && aOp(p, set.def[i], o) != a) i++;
  if (i == set.n || (!whole && o >= ops)) return;
  OpVal& x = bank_[bankOf(p)].v[o][i];
  if (x.pending) return;
  if (knob) { if (x.v != v) { x.v = v; x.st = O_READ; if (x.orig < 0) x.orig = v; changed(); } return; }
  if (x.st == O_SENDING && (!asked || (int32_t)(asked - x.at) <= 0)) return;     // from before the change
  uint32_t since = cache_[p].soundAt;
  if (since && asked && (int32_t)(asked - since) < 0) return;
  if (x.st == O_SENDING && v != x.v && x.tries++ < 1) { x.pending = true; return; }   // once more
  if (x.st == O_SENDING) { x.st = v == x.v ? O_CONFIRMED : O_REFUSED; changed(); }
  if (x.v != v) {
    if (x.st == O_CONFIRMED) x.st = O_READ;                  // changed on the machine since
    x.v = v; changed();
  }
  if (x.orig < 0) x.orig = v;
}

// ---------------------------------------------------------------- saving
bool Seqtrak::canSave() const {
  Engine e = engine(sel_);
  if (e == E_KIT || e == E_SAMPLER) return false;
  return cache_[sel_].dirty || opsChanged(cur());
}
void Seqtrak::save() {
  if (!canSave() || save_ == SV_WANT || save_ == SV_SENT) return;
  save_ = playing_ ? SV_STOP : SV_WANT; savePart_ = sel_; saveAt_ = now_; saveNote_[0] = 0;
  changed();
}
void Seqtrak::saved(bool ok, const char* note) {
  save_ = ok ? SV_OK : SV_FAIL; saveAt_ = now_;
  snprintf(saveNote_, sizeof saveNote_, "%s", note);
  if (ok) {                                                  // now the copy is the sound as it is
    cache_[savePart_].dirty = false;
    if (bank_[bankOf(savePart_)].part == savePart_) keepOps(bank_[bankOf(savePart_)]);
    for (int k = 0; k < NTRIES; k++) if (tries_[k].addr == aName(savePart_)) tries_[k].n = 0;
    renameUntil_ = now_ + 4000;
  }
  changed();
}
bool Seqtrak::runSave(uint32_t now) {
  if (save_ == SV_WANT) {
    if (playing_ || sel_ != savePart_) { save_ = playing_ ? SV_STOP : SV_NONE; saveAt_ = now; changed(); return false; }
    bool busy = false;                                       // first let every change arrive
    if (canBank(sel_)) for (int o = 0; o < MAXOPS; o++) for (int i = 0; i < MAXDEFS; i++) busy |= cur().v[o][i].st == O_SENDING;
    if (busy && now - saveAt_ < 3000) return false;
    if (busy) { saved(false, "A change did not arrive"); return false; }
    if (!write(A_SAVE, (uint8_t)savePart_)) return false;
    save_ = SV_SENT; saveAt_ = now; changed();
    return true;
  }
  if (save_ == SV_SENT && now - saveAt_ > 4000) saved(false, "The SEQTRAK did not answer");
  if (save_ == SV_SENT) return true;                         // no questions while it writes
  if (save_ != SV_NONE && now - saveAt_ > (save_ == SV_FAIL ? 20000u : 4000u)) closeNote();
  if ((int32_t)(renameUntil_ - now) > 0 && (int32_t)(now - holdUntil_) >= 0 && want(aName(savePart_), now)) return true;
  return false;
}

// ---------------------------------------------------------------- the type of a drum track
// seqtrak-docs, docs/13-track-types.md: write 01 33 00 with the track and the type; the answer is 01 33 01 with the track
// and a result, 0 for done; the type itself is read at 01 1p 3C. It erases, so it goes out once and is never repeated.
void Seqtrak::openRetype() {
  if (!canRetype() || save_ == SV_WANT || save_ == SV_SENT || rt_ == RT_WAIT) return;
  rt_ = RT_PICK; rtPart_ = sel_; rtType_ = 0; rtAt_ = now_; mapTouch_ = 0; mapHidden_ = true;
  changed();
}
void Seqtrak::pickType(int type) {
  if (rt_ != RT_PICK) return;
  if (type == cache_[rtPart_].type || type < 1 || type > 3) { closeRetype(); return; }
  rtType_ = type; rt_ = RT_ASK; rtAt_ = now_;
  changed();
}
void Seqtrak::confirmType() {
  if (rt_ != RT_ASK && rt_ != RT_STOP) return;
  rt_ = playing_ ? RT_STOP : RT_WAIT; rtAt_ = now_; rtSent_ = false;
  changed();
}
void Seqtrak::retypeFail(const char* why) { rt_ = RT_FAIL; rtNote_ = why; rtAt_ = now_; changed(); }
void Seqtrak::retypeAnswer(int p, int result) {
  static const char* const WHY[] = {"", "", "Stop playing first", "It is sampling", "Leave the mixer or Song mode", "Close the content manager", "It is busy"};
  if (p > 6) return;
  if (rt_ == RT_WAIT && rtSent_ && p == rtPart_ && result > 1) { retypeFail(result < 7 ? WHY[result] : "It gave no reason"); return; }
  for (int k = 0; k < NTRIES; k++) if (tries_[k].addr == aType(p)) tries_[k].n = 0;
  if (!(rt_ == RT_WAIT && p == rtPart_)) ask(aType(p));      // changed on the machine itself
}
bool Seqtrak::runRetype(uint32_t now) {
  if (rt_ == RT_NONE) return false;
  if (rt_ == RT_WAIT) {
    if (!rtSent_) {
      if (playing_ || sel_ != rtPart_) { rt_ = playing_ ? RT_STOP : RT_NONE; changed(); return false; }
      if (now - rtAt_ > 1000) { retypeFail("Not sent, nothing changed"); return false; }
      if (!write(A_RETYPE, rtPart_ << 7 | rtType_, 2)) return true;
      rtSent_ = true; rtAt_ = now;
      return true;
    }
    if (cache_[rtPart_].type == rtType_) { rt_ = RT_OK; rtAt_ = now; changed(); return false; }
    if (now - rtAt_ > 8000) { retypeFail("No answer. Check the track"); return false; }
    if (now - rtAt_ > 400) want(aType(rtPart_), now);        // the answer may get lost; only the type itself is proof
    return true;                                             // no other questions while it works
  }
  uint32_t limit = rt_ == RT_OK ? 2500 : 20000;
  if (sel_ != rtPart_ || (rt_ == RT_PICK && !canRetype()) || now - rtAt_ > limit) closeRetype();
  return false;
}

// ---------------------------------------------------------------- the category map
// SEQTRAK User Guide, 5.7.2 to 5.7.4: two rows of eight keys.
static const char* const K_DRUM[16] = {"KICK", "SNARE", "RIM", "CLAP", "SNAP", "CLOSED|HIHAT", "OPEN|HIHAT", "SHAKER|TAMB.",
                                       "RIDE", "CRASH", "TOM", "BELL", "CONGA|BONGO", "WORLD", "SFX", "FAVO-|RITE"};
static const char* const K_SYNTH[16] = {"BASS", "SYNTH|LEAD", "PIANO", "KEY-|BOARD", "ORGAN", "PAD", "STRINGS", "BRASS",
                                        "WOOD|WIND", "GUITAR", "WORLD", "MALLET", "BELL", "RHYTH-|MIC", "SFX", "FAVO-|RITE"};
static const char* const K_SMP[16] = {"VOCAL|COUNT", "VOCAL|PHRASE", "SING-|ING", "ROBOT|VOCAL", "RISER", "LASER|SCI-FI", "IMPACT", "NOISE|DIST.",
                                      "AM-|BIENT", "SFX", "SCRAT-|CH", "NATURE|ANIMAL", "HIT|STAB", "PERCUS|SION", "RECOR-|DED", "FAVO-|RITE"};
const char* const* Seqtrak::mapLabels() const {
  Engine e = engine(sel_);
  return e == E_SAMPLER ? K_SMP : e == E_SYNTH || e == E_DX ? K_SYNTH : K_DRUM;
}
static bool startsCategory(int p, int i) {
  if (i < 0) return false;
  if (p == 10) return i == 0 || SAMPLES[i].cat != SAMPLES[i - 1].cat;
  return i == 0 || i == 855 || i == 1932 || PRESETS[i].cat != PRESETS[i - 1].cat;
}
int Seqtrak::categoryKey() const {                   // the categories are in the order of the keys
  int i = cache_[sel_].preset, first = sel_ == 10 || i < 855 ? 0 : i < 1932 ? 855 : 1932, k = -1;
  if (i < 0) return -1;
  for (int j = first; j <= i; j++) if (startsCategory(sel_, j)) k++;
  return k < 15 ? k : -1;
}
bool Seqtrak::mapShown() const {
  if (mapTouch_ && now_ - mapTouch_ < 10000) return true;
  return mapMode_ > 0 && padMode_ == mapMode_ && !mapHidden_;
}
// While a key does something else than its step, the machine says so (01 10 18), but not in any documented way. A jump
// to the first sound of another category gives it away: whatever the keys were doing then is the category jump.
void Seqtrak::learnJump(int p, int before, int after) {
  if (p != sel_ || padMode_ <= 0 || padMode_ == 2 || before < 0 || after < 0) return;   // 2: seen with a track knob held
  if (after - before <= 1 && before - after <= 1) return;
  if (startsCategory(p, after)) mapMode_ = padMode_;
}

void Seqtrak::onMidi(uint8_t st, uint8_t d1, uint8_t d2) {
  if (st == 0xFA || st == 0xFB || st == 0xFC) {
    bool on = st != 0xFC;
    if (on != playing_) { playing_ = on; changed(); }
    return;
  }
  int ch = st & 15;
  if ((st & 0xF0) == 0xB0) { cc(ch, d1, d2); return; }
  if ((st & 0xF0) != 0xC0) return;
  int n = lsb_[ch] * 128 + d1;
  if (msb_[ch] == 63 && ch < 10) {
    bool preset = n < 2032;
    if (save_ == SV_SENT && ch == savePart_ && !preset) saved(true, "");   // it went over to the new copy
    soundChanged(ch, preset ? n : -1, preset ? PRESETS[n].name : nullptr, true);
  } else if (msb_[ch] == 62 && ch < 7) {              // the sampler: the channel is the slot, not the track
    if (ch != element_[10]) { element_[10] = ch; }
    bool preset = n < 392;
    soundChanged(10, preset ? n : -1, preset ? SAMPLES[n].name : nullptr, true);
  } else if (msb_[ch] >= 32 && msb_[ch] <= 38 && ch < 7) {   // a kit: the bank is the track, the channel the sound
    int p = msb_[ch] - 32;
    element_[p] = ch;
    bool preset = n < 855;
    soundChanged(p, preset ? n : -1, preset ? PRESETS[n].name : nullptr, true);
  }
}

static int norm(int raw, int mid, int top, int lo, int hi) {  // piecewise: 0..mid..top to lo..mid'..hi
  int c = (lo + hi + 1) / 2;
  return raw <= mid ? lo + raw * (c - lo) / mid : c + ((raw - mid) * (hi - c) + (top - mid) / 2) / (top - mid);
}
void Seqtrak::learnRaw(Pid id, int p, int raw, uint32_t asked) {
  Part& c = cache_[p];
  if (c.heard[id] && now_ - c.heard[id] < 400) return;        // being turned: this may be older than the knob
  if (c.heard[id] && asked && (int32_t)(asked - c.heard[id]) < 0) return;
  bool el = perElement(id, p);
  int v = raw;
  switch (id) {
    case P_PAN: case P_PITCH: case P_MODAMT: case P_MODFREQ: case P_MODFB: v = raw - 64; break;
    case P_ATTACK: case P_DECAY: v = el ? raw : raw - 64; break;
    // The filter reads back in its own units: 0-256-512 (low-pass, open, high-pass) and 0-16-127. How the knob maps
    // to them is not documented, so a value heard from the knob stays until the read-back itself changes.
    case P_CUTOFF:
      if (c.v[id] != NEVER && (c.ownCut || c.rawCut == raw)) { c.rawCut = raw; c.ownCut = false; return; }
      c.rawCut = raw; v = norm(raw, 256, 512, -64, 63); break;
    case P_RESO:
      if (c.v[id] != NEVER && (c.ownRes || c.rawRes == raw)) { c.rawRes = raw; c.ownRes = false; return; }
      c.rawRes = raw; v = norm(raw, 16, 127, 0, 127); break;
    case P_EQHI: case P_EQLO: v = el ? (raw - 64) * 120 / 32 : (raw - 64) * 5; break;   // tenths of a dB
    case P_PEGAL: case P_PEGDL: v = raw - 128; break;
    default: break;
  }
  if (id == P_GATE && c.v[id] != v) c.v[P_DECAY] = NEVER;     // its decay is at another address
  set(id, p, v);
}
void Seqtrak::setName(int p, const char* s, uint8_t src) {
  Part& c = cache_[p];
  if (!s[0] || src < c.nameSrc) return;
  if (src == N_SPELLED && c.nameSrc == N_FULL) return;
  bool same = !strncmp(c.name, s, sizeof c.name - 1);
  if (src == N_SPELLED && strlen(s) >= LETTERS && !strncmp(c.name, s, LETTERS)) same = true;   // it was cut short
  if (same) { c.nameSrc = src; return; }
  if (c.name[0] && c.nameSrc >= N_SPELLED) {                  // another sound since: its settings too
    clearPart(p, false);
    memset(tries_, 0, sizeof tries_);
  }
  c.nameSrc = src;
  strncpy(c.name, s, sizeof c.name - 1); c.name[sizeof c.name - 1] = 0;
  c.preset = -1;
  if (p == 10) {                                              // only 21 characters are read: they may fit several
    int hits = 0, at = -1;
    for (int i = 0; i < 392; i++) if (!strncmp(SAMPLES[i].name, s, LETTERS)) { hits++; at = i; }
    if (hits == 1) c.preset = at;
  }
  else for (int i = 0; i < 2032; i++) if (!strcmp(PRESETS[i].name, s)) { c.preset = i; break; }
  if (p == sel_) changed();
}

void Seqtrak::letter(int p, int i, uint8_t ch) {
  Part& c = cache_[p];
  if (i >= LETTERS) return;
  c.spelled[i] = ch >= 32 ? (char)ch : ch ? '?' : 0;
  c.got |= 1u << i;
  if (!ch) c.got |= ~0u << i;                                 // the end of the name: no need for the rest
  const uint32_t all = (1u << LETTERS) - 1;
  if ((c.got & all) == all && c.nameSrc < N_SPELLED) setName(p, c.spelled[0] ? c.spelled : "(empty)", N_SPELLED);
}

void Seqtrak::onSysex(const uint8_t* d, size_t n) {
  if (n < 11 || d[1] != 0x43 || (d[2] & 0x70) != 0x10 || d[3] != 0x7F || d[4] != 0x1C || d[5] != 0x0C) return;
  uint32_t a = A(d[6], d[7], d[8]), asked = 0;
  const uint8_t* x = d + 9;
  int len = (int)n - 10;
  if (!answered_) { answered_ = true; hello_ = 0; memset(tries_, 0, sizeof tries_); changed(); }
  for (int i = 0; i < 3; i++) if (slot_[i].on && slot_[i].addr == a) { slot_[i].on = false; asked = slot_[i].at; nRep_++; }

  if (a == A_TEMPO && len >= 2) { int t = x[0] << 7 | x[1]; if (t != tempo_) { tempo_ = t; changed(); } return; }
  if (a == A_PLAY) { bool on = x[0] != 0; if (on != playing_) { playing_ = on; changed(); } return; }
  if (a == A_PART) {
    selKnown_ = true;
    if (x[0] < NPARTS && x[0] != sel_) { sel_ = x[0]; touched_ = -1; turn_ = 0; takeBank(); changed(); }
    return;
  }
  if (a == A_BTCC) {
    if ((x[0] & 0x70) == 0x70) hello_ = 100; else write(A_BTCC, 0x70);
    return;
  }
  if (a == A_PADS) {
    padHeard_ = true;
    if (x[0] != padMode_) { padMode_ = x[0]; mapHidden_ = false; changed(); }
    return;
  }
  if (a == A_SMPMUTE) { if (x[0] != smpMute_) { smpMute_ = x[0]; changed(); } return; }
  if (d[6] == 0x30 && d[8] == 0x29 && (d[7] & 0x70) == 0x50) {
    if ((d[7] & 15) == sel_ && mutePart_ == sel_ && x[0] != mute_) { mute_ = x[0]; changed(); }
    return;
  }
  if (a == A_RETYPED) { if (len >= 2) retypeAnswer(x[0], x[1]); return; }
  if (d[6] == 0x01 && d[7] == 0x32) {                         // about saving
    if (save_ != SV_SENT) return;
    char b[40]; int k = 0;
    for (int i = 0; i < len && i < 8; i++) k += snprintf(b + k, sizeof b - k, " %02X", x[i]);
    if (a == A_SAVED && len >= 6 && x[4] >= 32 && x[4] < 48) { saved(true, ""); holdUntil_ = now_ + 400; }
    else if (a == A_SAVED) { char n[40]; snprintf(n, sizeof n, "Answer:%s", b); saved(false, n); }
    return;
  }
  if ((d[6] == 0x31 || d[6] == 0x41 || d[6] == 0x42 || d[6] == 0x48 || d[6] == 0x49) && (d[7] & 15) < 10 && canBank(d[7] & 15))
    opReply(a, len >= 2 ? x[0] << 7 | x[1] : x[0], asked, false);   // some are on a knob page as well, so carry on
  if (a == A_PROJ) {
    if (proj_ >= 0 && proj_ != x[0]) {
      int s = sel_;
      for (int p = 0; p < NPARTS; p++) { clearPart(p, true); cache_[p].soundAt = now_ | 1; }
      memset(tries_, 0, sizeof tries_); sel_ = s; holdUntil_ = now_ + 300; changed();
    }
    proj_ = x[0];
    return;
  }
  if (a == A_SMPEL) {
    if (x[0] < 7 && x[0] != element_[10]) { element_[10] = x[0]; soundChanged(10, -1, nullptr, false); touched_ = -1; }
    return;
  }
  if (d[6] == 0x01 && (d[7] & 0x70) == 0x10 && (d[7] & 15) < NPARTS) {
    int p = d[7] & 15;
    if (d[8] == 0x30) { setPage(p, x[0], true); return; }
    if (d[8] == 0x3C) {
      if (x[0] != cache_[p].type) {
        bool was = cache_[p].type != 0;
        cache_[p].type = x[0];
        if (was) { soundChanged(p, -1, nullptr, false); if (p == sel_) touched_ = -1; }     // it has another sound as well now
        changed();
      }
      return;
    }
    if (d[8] == 0x33 && len >= 2) {                           // only believed if it fits this kind of track
      int num = x[0] << 7 | x[1]; Engine e = engine(p);
      bool fits = e == E_DRUM ? num > 0 && num < 855 : e == E_SYNTH ? num >= 855 && num < 1932 : e == E_DX && num >= 1932 && num < 2032;
      if (fits && !cache_[p].nameSrc) setName(p, PRESETS[num].name, N_NUMBER);
      return;
    }
    if (d[8] == 0x3D) {
      if (engine(p) == E_KIT && x[0] < 7 && x[0] != element_[p]) {
        element_[p] = x[0]; soundChanged(p, -1, nullptr, false); if (p == sel_) touched_ = -1;
      }
      return;
    }
    if (d[8] == 0x35) {                                       // seven characters after each byte of top bits
      char s[36]; int k = 0;
      for (int i = 0; i < len && k < 35; i++) {
        if (i % 8 == 0) continue;
        if (!x[i]) break;
        s[k++] = (x[i / 8 * 8] >> (i % 8 - 1) & 1) || x[i] < 32 ? '?' : (char)x[i];
      }
      s[k] = 0;
      uint32_t since = cache_[p].soundAt;                     // an answer from before the sound changed is stale
      if (since && (now_ - since < 150 || (asked && (int32_t)(asked - since) < 0))) return;
      if (p != 10) setName(p, s, N_FULL);
      return;
    }
    return;
  }
  bool slot = d[6] == 0x50 && d[7] == (element_[10] << 4 | 0x0A);
  if ((slot || (d[6] == 0x31 && d[7] < 10)) && d[8] < 24) {
    uint32_t since = cache_[slot ? 10 : d[7]].soundAt;
    if (d[8] % 8 && !(since && asked && (int32_t)(asked - since) < 0)) letter(slot ? 10 : d[7], d[8] / 8 * 7 + d[8] % 8 - 1, x[0]);
    return;
  }
  for (int p = 0; p < NPARTS; p++)
    for (int i = 0; i < P_COUNT; i++) {
      int sz;
      if (addrOf((Pid)i, p, &sz) != a || len < sz) continue;
      int raw = x[0];
      if (sz == 2) raw = x[0] << 7 | x[1];
      if (sz == 4) {                                          // a position in the sample, in frames
        uint32_t w = (uint32_t)(x[0] & 7) << 21 | (uint32_t)x[1] << 14 | (uint32_t)x[2] << 7 | x[3];
        raw = (int)w;
      }
      int was = cache_[p].v[i];
      learnRaw((Pid)i, p, raw, asked);
      if (!asked && p == sel_ && was != NEVER && was != cache_[p].v[i] && pageOf((Pid)i, p) >= 0) {   // turned, not asked for
        if (i != P_VOL && i != P_PAN) cache_[p].dirty = true;
        touched_ = i == P_PORTASW ? P_PORTA : i; touchedAt_ = now_;
        if (!pageLive_) setPage(p, pageOf((Pid)i, p), false);
        changed();
      }
      return;
    }
}

// ---------------------------------------------------------------- as text
const char* Seqtrak::soundName() const { return cache_[sel_].name; }
const char* Seqtrak::category() const {
  int i = cache_[sel_].preset;
  if (i < 0) return "";
  return CATEGORIES[sel_ == 10 ? SAMPLES[i].cat : PRESETS[i].cat];
}
const char* Seqtrak::label(Pid id) const {
  switch (id) {
    case P_SOUND: return "SOUND";
    case P_PITCH: return "PITCH";
    case P_PAN: return "PAN";
    case P_VOL: return "VOLUME";
    case P_MODE: return "VOICE";
    case P_LEVEL: return "LEVEL";
    case P_ATTACK: return "ATTACK";
    case P_DECAY: return engine(sel_) == E_SYNTH ? "DEC/REL" : "DECAY";
    case P_CUTOFF: return "CUTOFF";
    case P_RESO: return "RESO";
    case P_REVERB: return "REVERB";
    case P_DELAY: return "DELAY";
    case P_EQHI: return "EQ HIGH";
    case P_EQLO: return "EQ LOW";
    case P_PORTA: return "GLIDE";
    case P_ARP: return "ARP";
    case P_ARPGATE: return "GATE";
    case P_ARPSPEED: return "SPEED";
    case P_ALGO: return "ALGO";
    case P_MODAMT: return "MOD AMT";
    case P_MODFREQ: return "MOD FREQ";
    case P_MODFB: return "FEEDBACK";
    case P_START: return "START";
    case P_END: return "END";
    case P_LOOP: return "LOOP";
    case P_LOOPLEN: return "LOOP LEN";
    case P_PEGAL: return "ATK LEV";
    case P_PEGAT: return "ATK TIME";
    case P_PEGDL: return "DEC LEV";
    case P_PEGDT: return "DEC TIME";
    default: return "";
  }
}
void Seqtrak::range(Pid id, int& lo, int& hi) const {
  bool el = perElement(id, sel_);
  lo = 0; hi = 127;
  switch (id) {
    case P_PAN: lo = -63; hi = 63; break;
    case P_PITCH: lo = -24; hi = 24; break;
    case P_MODE: hi = 2; break;
    case P_ATTACK: case P_DECAY: if (!el) { lo = -64; hi = 63; } break;
    case P_CUTOFF: case P_MODAMT: case P_MODFREQ: case P_MODFB: lo = -64; hi = 63; break;
    case P_EQHI: case P_EQLO: lo = -120; hi = 120; break;
    case P_ARP: hi = 15; break;
    case P_ARPGATE: hi = 200; break;
    case P_ARPSPEED: hi = 9; break;
    case P_ALGO: hi = 11; break;
    case P_LOOP: hi = 1; break;
    case P_PEGAL: case P_PEGDL: lo = -128; hi = 127; break;
    case P_START: case P_LOOPLEN: case P_END: {
      int e = cache_[sel_].v[P_END], l = cache_[sel_].v[P_LOOPLEN], s = cache_[sel_].v[P_START];
      hi = e; if (l > hi) hi = l; if (s > hi) hi = s; if (hi < 1) hi = 1;
      break;
    }
    default: break;
  }
}
void Seqtrak::text(Pid id, char* o, size_t cap) const {
  const Part& c = cache_[sel_];
  int v = c.v[id];
  if (id == P_SOUND) {
    if (c.preset >= 0) snprintf(o, cap, "%d", c.preset + 1);
    else snprintf(o, cap, "%s", c.name[0] && !(sel_ == 10 && strlen(c.name) >= LETTERS) ? "User" : "--");
    return;
  }
  if (v == NEVER) { snprintf(o, cap, "--"); return; }
  switch (id) {
    case P_PAN: if (!v) snprintf(o, cap, "C"); else snprintf(o, cap, "%c%d", v < 0 ? 'L' : 'R', abs(v)); return;
    case P_MODE: snprintf(o, cap, "%s", MODES[v < 0 || v > 2 ? 1 : v]); return;
    case P_CUTOFF: if (!v) snprintf(o, cap, "Open"); else snprintf(o, cap, "%s %d", v < 0 ? "LP" : "HP", abs(v)); return;
    case P_EQHI: case P_EQLO: snprintf(o, cap, "%s%d.%d", v < 0 ? "-" : v ? "+" : "", abs(v) / 10, abs(v) % 10); return;
    case P_PORTA: if (!v || c.v[P_PORTASW] == 0) snprintf(o, cap, "Off"); else snprintf(o, cap, "%d", v); return;
    case P_ARP: snprintf(o, cap, "%s", ARPS[v & 15]); return;
    case P_ARPGATE: snprintf(o, cap, "%d%%", v); return;
    case P_ARPSPEED: snprintf(o, cap, "%s", SPEEDS[v < 0 || v > 9 ? 3 : v]); return;
    case P_ALGO: snprintf(o, cap, "%d", v + 1); return;
    case P_LOOP: snprintf(o, cap, "%s", v ? "On" : "Off"); return;
    case P_START: case P_END: case P_LOOPLEN: {               // seconds at 44.1 kHz
      int cs = (int)((int64_t)v * 100 / 44100);
      snprintf(o, cap, "%d.%02ds", cs / 100, cs % 100); return;
    }
    default: break;
  }
  int lo, hi; range(id, lo, hi);
  snprintf(o, cap, lo < 0 && v > 0 ? "+%d" : "%d", v);
}
