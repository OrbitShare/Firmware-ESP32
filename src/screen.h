#pragma once
#include <stdint.h>

// The name in the ribbon: 130x40, 4 bits a pixel (tools/name_mask.py).
constexpr int kNameW = 130, kNameH = 40;
constexpr int kNameBytes = kNameW * kNameH / 2;

// What the status screen shows (boards built with HAS_DISPLAY).
struct ScreenState {
  bool car = false;
  uint16_t major = 0, minor = 0;
  int level = 0, levels = 5;  // power level index and count
  int8_t dbm = 0;
  char code[17] = "";  // shop visit code / car code, drawn as a QR
  // The partner's name as a coverage mask (kNameBytes), nullptr = none set.
  const uint8_t *name = nullptr;
  uint32_t nameVersion = 0;  // changes whenever the name does
};

#if HAS_DISPLAY
void screenBegin();
void screenShow(const ScreenState &s);
void screenTick();  // call often: the signal animation
#else
inline void screenBegin() {}
inline void screenShow(const ScreenState &) {}
inline void screenTick() {}
#endif
