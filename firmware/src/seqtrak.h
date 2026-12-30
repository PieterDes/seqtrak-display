// What the display knows about the SEQTRAK, and how it finds out. No hardware dependencies.
// Addresses and value ranges: Yamaha SEQTRAK Data List, by way of github.com/jaeggerr/seqtrak-docs.
#pragma once
#include <stdint.h>
#include "ble_midi.h"

enum Engine : uint8_t { E_DRUM, E_KIT, E_SYNTH, E_DX, E_SAMPLER };

enum Pid : uint8_t {
  P_SOUND, P_PITCH, P_PAN, P_VOL, P_MODE, P_LEVEL,
  P_ATTACK, P_DECAY, P_CUTOFF, P_RESO,
  P_REVERB, P_DELAY, P_EQHI, P_EQLO,
  P_PORTA, P_ARP, P_ARPGATE, P_ARPSPEED,
  P_ALGO, P_MODAMT, P_MODFREQ, P_MODFB,
  P_START, P_END, P_LOOP, P_LOOPLEN,
  P_PEGAL, P_PEGAT, P_PEGDL, P_PEGDT,
  P_PORTASW, P_GATE, P_COUNT
};

struct PageDef { const char* title; uint8_t pid[4]; };

// The editor. One setting: of a DX operator (49 o9 al) or of a synth layer (41 ep al, 42 ep al), or of the whole sound
// (48 09 al; 31 4p al; and 31 1p al, written here as al | 0x80).
enum OpFmt : uint8_t { F_NUM, F_PCT, F_NOTE, F_HZ, F_DB };
struct OpDef { const char* label; uint8_t ah, al, size; int16_t lo, hi, zero; const char* const* names; OpFmt fmt; };
enum OpPic : uint8_t { PIC_ALGO, PIC_RATIO, PIC_ENV, PIC_KEYS, PIC_LFO, PIC_PEG,
                       PIC_MIX, PIC_WAVE, PIC_TUNE, PIC_FILT, PIC_AEG, PIC_FEG, PIC_PEGS, PIC_ELFO, PIC_EQ, PIC_RANGE, PIC_SLFO, PIC_ALL };
struct OpPage { const char* title; OpPic pic; uint8_t n, set[6]; };
// DX: four operators, and "operator" 4 for the settings of the whole sound
static const int NOPS = 5, NOPDEFS = 25, OP_ALL = 4;
enum { S_ON, S_R1, S_R2, S_R3, S_R4, S_L1, S_L2, S_L3, S_L4, S_KRATE, S_KLD, S_KRD, S_KLC, S_KRC, S_AMD, S_VEL, S_LEVEL, S_FB, S_FBT,
       S_PMD, S_PEG, S_MODE, S_COARSE, S_FINE, S_DETUNE };
enum { G_ALGO, G_BEND, G_WAVE, G_SPEED, G_DELAY, G_DEPTH, G_R1, G_R2, G_R3, G_R4, G_L1, G_L2, G_L3, G_L4, NGDEFS };
// Synth: eight layers, and "layer" 8 for the whole sound
static const int NLAYERS = 8, LAY_ALL = 8;
enum { Y_ON, Y_LEVEL, Y_PAN, Y_LVEL, Y_SRC, Y_WAVE, Y_XA, Y_WAIT, Y_RPAN, Y_COARSE, Y_FINE, Y_PKEY, Y_RPITCH, Y_PVEL,
       Y_FTYPE, Y_CUT, Y_RES, Y_FDEPTH, Y_FVEL, Y_HPF, Y_GAIN, Y_FKEY,
       Y_FT0, Y_FT1, Y_FT2, Y_FT3, Y_FT4, Y_FL0, Y_FL1, Y_FL2, Y_FL3, Y_FL4,
       Y_AT1, Y_AT2, Y_AT3, Y_AT4, Y_AL0, Y_AL1, Y_AL2, Y_AL3,
       Y_LWAVE, Y_LSPEED, Y_LSYNC, Y_LRANGE, Y_LEXT, Y_LPITCH, Y_LFILT, Y_LAMP, Y_LDELAY, Y_LFADE,
       Y_PT0, Y_PT1, Y_PT2, Y_PT3, Y_PT4, Y_PDEPTH, Y_PL0, Y_PL1, Y_PL2, Y_PL3, Y_PL4,
       Y_EQT, Y_EQQ, Y_EF1, Y_EG1, Y_EF2, Y_EG2, Y_KLO, Y_KHI, Y_VLO, Y_VHI, NYDEFS };
enum { Z_WAVE, Z_SPEED, Z_SYNC, Z_TEMPO, Z_DELAY, Z_FADE, Z_RESET, Z_T1, Z_D1, Z_T2, Z_D2, Z_T3, Z_D3,
       Z_AA, Z_AD, Z_AS, Z_AR, Z_FA, Z_FD, Z_FS, Z_FR, Z_FE, NZDEFS };
static const int MAXOPS = 9, MAXDEFS = NYDEFS, NBANKS = 4;
enum SaveState : uint8_t { SV_NONE, SV_WANT, SV_SENT, SV_OK, SV_FAIL, SV_STOP };

// Changing a drum track into a drum, a drum kit or a synth track. RT_PICK to RT_STOP are pages on the screen.
enum Retype : uint8_t { RT_NONE, RT_PICK, RT_ASK, RT_STOP, RT_WAIT, RT_OK, RT_FAIL };

static const int NPARTS = 11;
static const int NEVER = -2147483647;

class Seqtrak : public MidiSink {
 public:
  // Sends one SysEx; returns false when it cannot go out right now.
  typedef bool (*SendFn)(const uint8_t* data, size_t len, void* ctx);
  void begin(SendFn send, void* ctx) { send_ = send; ctx_ = ctx; }

  void connected(uint32_t now);
  void disconnected();
  void run(uint32_t now);
  void onMidi(uint8_t st, uint8_t d1, uint8_t d2) override;
  void onSysex(const uint8_t* d, size_t n) override;
  void turnPage(int dir);            // from the touch screen: changes the display only

  // --- state for the screen ---
  bool isConnected() const { return up_; }
  bool answers() const { return up_ && answered_; }
  int part() const { return sel_; }
  Engine engine(int p) const;
  int page() const;
  int pageCount() const;
  const PageDef& pageDef() const;
  bool known(Pid id) const { return cache_[sel_].v[id] != NEVER; }
  int value(Pid id) const { return cache_[sel_].v[id]; }
  void text(Pid id, char* out, size_t cap) const;
  const char* label(Pid id) const;
  void range(Pid id, int& lo, int& hi) const;
  int trackVolume() const { return cache_[sel_].v[P_VOL]; }
  bool muted() const { return mute_ > 0 || (sel_ == 10 && smpMute_ >= 0 && smpMute_ >> element_[10] & 1); }   // the track, or this sample of it
  const char* soundName() const;
  const char* category() const;
  // The category map: which of the 16 drum keys jumps to which category while the sound knob is held.
  bool mapShown() const;
  void toggleMap() { mapTouch_ = mapShown() ? 0 : now_ | 1; if (!mapTouch_) mapHidden_ = true; changed(); }
  const char* const* mapLabels() const;          // 16 labels, lines separated by '|'
  int categoryKey() const;                       // the key of the current sound's category, or -1
  int mapMode() const { return mapMode_; }       // learnt from the first jump; worth keeping when switched off
  void setMapMode(int m) { mapMode_ = m; }
  int padMode() const { return padMode_; }
  // Editing the operators or layers of the sound from the touch screen.
  bool canEdit() const { return engine(sel_) == E_DX || engine(sel_) == E_SYNTH; }
  bool editing() const { return edit_ && canEdit(); }
  bool layers() const { return engine(sel_) == E_SYNTH; }    // eight layers, not four operators
  int opAll() const { return layers() ? LAY_ALL : OP_ALL; }
  void toggleEdit();
  int op() const { return cur().op; }
  int opPages() const;
  int opPage() const { return cur().page[all()]; }
  const OpPage& opPageAt(int i) const;
  const OpPage& opPageDef() const { return opPageAt(opPage()); }
  int opCell() const { int c = cur().cell[all()], n = opPageDef().n; return c < n ? c : n - 1; }
  int opSel() const { return opPageDef().set[opCell()]; }   // the setting on the slider
  void chooseOp(int o) { cur().op = o >= 0 && o <= opAll() ? o : 0; changed(); }
  void openOpPage(int i) { cur().page[all()] = i; menu_ = false; changed(); }
  void turnOpPage(int dir) { openOpPage((opPage() + dir + opPages()) % opPages()); }
  bool opMenu() const { return menu_ && editing(); }        // all pages at a glance
  void toggleOpMenu() { menu_ = !menu_; changed(); }
  void chooseOpCell(int k) { cur().cell[all()] = k; changed(); }
  int opDefs() const;
  const OpDef& opDef(int i) const;
  int opValueOf(int o, int i) const { int v = cur().v[o][i].v; return v < 0 ? NEVER : v; }   // as sent, or NEVER
  int opValue(int i) const { return opValueOf(op(), i); }
  int opState(int i) const { return cur().v[op()][i].st; }  // O_*
  void opText(int i, char* out, size_t cap) const;
  const char* waveName(const char** category) const;         // of the layer on screen
  void setOp(int i, int v);
  bool canUndo() const;
  void undo();
  enum { O_READ, O_SENDING, O_CONFIRMED, O_REFUSED };
  // Saving the sound as a user sound.
  bool canSave() const;                          // something was changed since the sound was loaded
  void save();
  SaveState saving() const { return save_; }
  const char* saveNote() const { return saveNote_; }
  void closeNote() { save_ = SV_NONE; changed(); }
  // The type of a drum track, numbered as the SEQTRAK does: 1 drum, 2 synth, 3 drum kit; 0 not known yet.
  bool canRetype() const { return sel_ < 7 && cache_[sel_].type; }
  int trackType() const { return cache_[sel_].type; }
  Retype retype() const { return rt_; }
  int retypeTo() const { return rtType_; }
  const char* retypeNote() const { return rtNote_; }
  void openRetype();
  void pickType(int type);                       // proposes it; nothing is sent yet
  void confirmType();                            // sends it: erases the track's patterns and its sound
  void closeRetype() { if (rt_ != RT_WAIT) { rt_ = RT_NONE; changed(); } }
  int element() const { return element_[sel_]; }
  int tempo() const { return tempo_; }
  bool playing() const { return playing_; }
  int touched() const { return touched_; }     // the parameter last turned, or -1
  uint32_t touchedAt() const { return touchedAt_; }
  uint32_t version() const { return version_; }  // changes with anything visible
  uint32_t requests() const { return nReq_; }
  uint32_t replies() const { return nRep_; }
  static const char* partName(int p);

 private:
  enum { N_NONE, N_NUMBER, N_SPELLED, N_FULL };   // a better source replaces a lesser one
  struct Part {
    int32_t v[P_COUNT];
    uint32_t heard[P_COUNT];         // when a knob message last set it
    int16_t rawCut, rawRes;          // what the machine reads back for the value shown
    bool ownCut, ownRes;
    uint32_t soundAt;                // when its sound last changed
    char name[36];
    uint8_t nameSrc, nameTries;      // where the name came from: N_*; how often it was asked for
    char spelled[24]; uint32_t got;  // the name read letter by letter, if it does not come in one piece
    int16_t preset;                  // index into PRESETS / SAMPLES, -1 unknown
    bool dirty;                      // a knob changed the sound
    uint8_t type;                    // 0 not read, 1 drum, 2 synth, 3 kit, 4 DX, 5 sampler
  };
  struct Slot { uint32_t addr, at; bool on; };
  struct OpVal { int16_t orig, v; uint32_t at; uint8_t st, tries : 4, pending : 1; };   // -1: not read
  // What the editor knows of one track's sound, and where it was: the DX track, the two synths, and one for the drum tracks
  // that hold a synth sound.
  struct Bank { int8_t part; uint8_t op, page[2], cell[2]; OpVal v[MAXOPS][MAXDEFS]; };

  static int bankOf(int p) { return p == 9 ? 0 : p == 7 ? 1 : p == 8 ? 2 : 3; }
  Bank& cur() { return bank_[bankOf(sel_)]; }
  const Bank& cur() const { return bank_[bankOf(sel_)]; }
  int all() const { return cur().op == opAll(); }
  void clearOps(Bank& k);
  bool canBank(int p) const;
  void takeBank();
  void keepOps(Bank& k);
  bool runEdit(uint32_t now);
  bool runSave(uint32_t now);
  bool runRetype(uint32_t now);
  void retypeAnswer(int p, int result);
  void retypeFail(const char* why);
  bool opsChanged(const Bank& k) const;
  void opReply(uint32_t a, int v, uint32_t asked, bool knob);
  void saved(bool ok, const char* note);
  void learnJump(int p, int before, int after);
  void changed() { version_++; }
  void clearPart(int p, bool all);
  void soundChanged(int p, int preset, const char* name, bool byKnob);
  bool ask(uint32_t addr);
  bool write(uint32_t addr, int v, int size = 1);
  uint32_t addrOf(Pid id, int p, int* size) const;
  bool perElement(Pid id, int p) const;
  void learnRaw(Pid id, int p, int raw, uint32_t asked);
  void learnKnob(Pid id, int p, int v);
  void set(Pid id, int p, int v);
  void cc(int ch, uint8_t n, uint8_t v);
  void setName(int p, const char* s, uint8_t src);
  void letter(int p, int i, uint8_t ch);
  void setPage(int p, int page, bool fromMachine);
  bool want(uint32_t addr, uint32_t now);
  bool askMissing(int p, uint32_t now, bool withPage);
  int pageOf(Pid id, int p) const;

  SendFn send_ = nullptr; void* ctx_ = nullptr;
  bool up_ = false, answered_ = false, playing_ = false;
  bool pageLive_ = false;            // the page register has been seen to change
  uint32_t now_ = 0, helloAt_ = 0, nextAsk_ = 0, holdUntil_ = 0, rereadAt_ = 0;
  int hello_ = 0, rereadPart_ = -1;
  bool selKnown_ = false, spare_ = false; int proj_ = -1;
  int sel_ = 0, tempo_ = 0, turn_ = 0, idlePart_ = 0;
  uint8_t pageReg_[NPARTS], pageNow_[NPARTS], element_[NPARTS];
  uint8_t msb_[16], lsb_[16];
  Part cache_[NPARTS];
  Slot slot_[3];
  static const int NTRIES = 96;
  struct { uint32_t addr, at; uint8_t n; } tries_[NTRIES];
  int padMode_ = 0, mapMode_ = -1;   // what the drum keys do now; the value that means "categories"
  uint32_t padAsk_ = 0, mapTouch_ = 0; bool mapHidden_ = false, padHeard_ = false;
  int touched_ = -1; uint32_t touchedAt_ = 0, version_ = 1;
  bool edit_ = false, menu_ = false; int opTurn_ = 0;
  Bank bank_[NBANKS];
  uint32_t opSent_ = 0;
  SaveState save_ = SV_NONE; int savePart_ = 0; uint32_t saveAt_ = 0, renameUntil_ = 0; char saveNote_[40] = "";
  int mute_ = -1, smpMute_ = -1, mutePart_ = -1; uint32_t muteAsk_ = 0; bool muteTurn_ = false;   // of the active track; -1 not read
  Retype rt_ = RT_NONE; int rtPart_ = 0, rtType_ = 0; uint32_t rtAt_ = 0; bool rtSent_ = false; const char* rtNote_ = "";
  uint32_t nReq_ = 0, nRep_ = 0;
};
