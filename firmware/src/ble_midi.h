// BLE-MIDI packet decoding and encoding. No hardware dependencies, so it can be tested on a computer.
// Framing follows the MIDI-over-BLE specification: a header byte, then messages each preceded by a one-byte
// timestamp; running status is allowed, and a SysEx may span several packets.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct MidiSink {
  virtual void onMidi(uint8_t status, uint8_t d1, uint8_t d2) = 0;
  virtual void onSysex(const uint8_t* data, size_t len) = 0;  // F0 .. F7 included
  virtual ~MidiSink() {}
};

class BleMidiDecoder {
 public:
  void reset() { inSysex_ = false; len_ = 0; }

  void packet(const uint8_t* p, size_t n, MidiSink& out) {
    if (n < 2 || !(p[0] & 0x80)) return;
    uint8_t running = 0;     // running status never crosses a packet
    bool stamped = false;    // the byte just read was a timestamp
    size_t i = 1;
    while (i < n) {
      uint8_t b = p[i];
      if (inSysex_) {
        if (!(b & 0x80)) { push(b); stamped = false; i++; continue; }
        // With bit 7 set: a timestamp, then F7, a real-time byte, or simply more data. Only an F7 that ends the
        // packet may come without its timestamp.
        if (!stamped && !(b == 0xF7 && i + 1 == n)) { stamped = true; i++; continue; }
        bool had = stamped;
        stamped = false;
        if (b == 0xF7) { push(b); if (!overflow_) out.onSysex(buf_, len_); inSysex_ = false; i++; continue; }
        if (b >= 0xF8) { out.onMidi(b, 0, 0); i++; continue; }
        inSysex_ = false;    // damaged: drop it and read this byte again as normal data
        stamped = had;
        continue;
      }
      if ((b & 0x80) && !stamped) { stamped = true; i++; continue; }
      uint8_t st = running;
      if (b & 0x80) { st = b; i++; }
      stamped = false;
      if (st == 0xF0) { inSysex_ = true; overflow_ = false; len_ = 0; push(0xF0); running = 0; continue; }
      if (st >= 0xF8) { out.onMidi(st, 0, 0); continue; }
      int need = dataLen(st);
      if (need < 0) { if (!(b & 0x80)) i++; continue; }   // a stray data byte
      if (i + need > n) return;
      for (int k = 0; k < need; k++) if (p[i + k] & 0x80) return;
      out.onMidi(st, need > 0 ? p[i] : 0, need > 1 ? p[i + 1] : 0);
      i += need;
      running = st < 0xF0 ? st : 0;
    }
  }

 private:
  static int dataLen(uint8_t st) {
    if (st < 0x80) return -1;
    if (st < 0xC0) return 2;
    if (st < 0xE0) return 1;
    if (st < 0xF0) return 2;
    switch (st) { case 0xF1: case 0xF3: return 1; case 0xF2: return 2; case 0xF6: return 0; }
    return -1;
  }
  void push(uint8_t b) { if (len_ < sizeof buf_) buf_[len_++] = b; else overflow_ = true; }

  uint8_t buf_[256];
  size_t len_ = 0;
  bool inSysex_ = false, overflow_ = false;
};

// A SysEx of at most 16 bytes in one packet: header, timestamp, message, timestamp, F7. Returns its length.
inline size_t bleMidiEncodeSysex(const uint8_t* s, size_t n, uint32_t ms, uint8_t* out, size_t cap) {
  if (n < 2 || n + 3 > cap) return 0;
  uint8_t hi = 0x80 | ((ms >> 7) & 0x3F), lo = 0x80 | (ms & 0x7F);
  out[0] = hi; out[1] = lo;
  memcpy(out + 2, s, n - 1);
  out[n + 1] = lo; out[n + 2] = 0xF7;
  return n + 3;
}
