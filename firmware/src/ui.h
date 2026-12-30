// The screen, 320 x 240: track, sound and volume on top, a picture of the page, and the four knobs below.
// Drawn band by band through one small buffer, because the board has no room for a whole frame.
#pragma once
#include "seqtrak.h"

enum Link : uint8_t { L_SEARCH, L_CONNECT, L_WAIT, L_READY };

class Ui {
 public:
  static const int W = 320, H = 240, BANDS = 3, BAND_H = 90;
  // A finger on the screen, called every 25 ms or so; x and y only count while down.
  void touch(Seqtrak& s, bool down, int x, int y, uint32_t now);
  template <class Canvas, class Push> void draw(const Seqtrak& s, Link link, uint32_t now, bool force, Canvas& c, Push push);
 private:
  void editTouch(Seqtrak& s, bool first, int x, int y, uint32_t now);
  uint32_t sig_[BANDS] = {0, 0, 0};
  bool down_ = false, slide_ = false; int step_ = 0, steps_ = 0, lastX_ = 0; uint32_t repeat_ = 0;
};
#include "ui.inl"
