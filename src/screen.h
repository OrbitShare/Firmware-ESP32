#pragma once
#include <stdint.h>

// What the status screen shows (boards built with HAS_DISPLAY).
struct ScreenState {
  bool car = false;
  uint16_t major = 0, minor = 0;
  int level = 0, levels = 5;  // power level index and count
  int8_t dbm = 0;
  char code[17] = "";  // shop visit code / car code, drawn as a QR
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
