// Status screen for boards with a display (ESP32-2432S028 "CYD": 2.8",
// 320x240). Built only when HAS_DISPLAY is set; Thai words are pre-rendered
// images from tools/gen_assets.py because the display library has no Thai font.
//
//  ┌ พาร์ทเนอร์                 Journey ┐
//  │  (bunny + rings)    ┌──────┐       │
//  │                     │  QR  │       │
//  │ ● กำลังส่งสัญญาณ      └──────┘       │
//  │ ▂▃▅▆▇ -6 dBm      สแกนเช็คอินร้านนี้ │
//  └                    TEST01 · 1-1    ┘
#if HAS_DISPLAY && !SCREEN_TEST
#include "screen.h"

#include <string.h>

#include "cyd_panel.h"
#include "screen_assets.h"

namespace {

CydPanel tft;
LGFX_Sprite wave(&tft);  // bunny + rings, redrawn for the animation

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
const uint16_t kSky = rgb(207, 233, 255);
const uint16_t kCard = rgb(255, 255, 255);
const uint16_t kNavy = rgb(40, 54, 93);
const uint16_t kPink = rgb(236, 106, 140);
const uint16_t kTeal = rgb(63, 174, 159);
const uint16_t kMuted = rgb(120, 130, 155);
const uint16_t kLine = rgb(226, 232, 242);

// Layout (landscape 320x240, card 8..312 x 8..232).
const int kWaveX = 14, kWaveY = 56, kWaveW = 146, kWaveH = 118;
const int kLeftX = 22;
const int kQrBox = 128, kQrX = 172, kQrY = 54;  // white box the QR sits in
const int kRightMid = kQrX + kQrBox / 2;

ScreenState shown;
bool hasShown = false;
uint32_t lastFrame = 0;

// Asset pixels are plain RGB565 (high byte first in the value). A bare
// uint16_t pointer would be read byte-swapped, which broke the pictures.
void img(int x, int y, int w, int h, const uint16_t *data) {
  tft.pushImage(x, y, w, h, (const lgfx::rgb565_t *)data);
}

// The bunny waving its flag: frames 0-3 played back and forth.
const uint16_t *const kBunny[] = {i_bunny0, i_bunny1, i_bunny2, i_bunny3};
const int kBunnyW = i_bunny0_w, kBunnyH = i_bunny0_h;

// The bunny over the rings: skip the transparent key pixels by hand.
void bunnyInto(LGFX_Sprite &s, int x0, int y0, const uint16_t *p) {
  for (int y = 0; y < kBunnyH; y++)
    for (int x = 0; x < kBunnyW; x++, p++)
      if (*p != ASSET_KEY) s.writePixel(x0 + x, y0 + y, *p);
}

void drawFrame() {
  tft.fillScreen(kSky);
  tft.fillRoundRect(8, 8, 304, 224, 18, kCard);
  img(20, 10, t_partner_w, t_partner_h, t_partner);
  img(300 - t_journey_w, 10, t_journey_w, t_journey_h, t_journey);
  tft.drawFastHLine(20, 50, 280, kLine);
  img(kLeftX + 14, 178, t_live_w, t_live_h, t_live);
}

// The same links the BOF prints on stickers (visitQrLink / partnerQrLink):
// https, so a phone camera opens the app, or the store when it has no app.
void drawQr(bool car, const char *code) {
  tft.fillRect(kQrX - 4, kQrY - 2, kQrBox + 8, 178, kCard);
  if (!code[0]) {
    tft.drawRoundRect(kQrX, kQrY, kQrBox, kQrBox, 10, kLine);
    img(kRightMid - t_nocode_w / 2, kQrY + kQrBox / 2 - 10, t_nocode_w, t_nocode_h, t_nocode);
  } else {
    char link[64];
    snprintf(link, sizeof link, "https://journey.orbitshare.co/%s/%s", car ? "partner" : "visit", code);
    tft.fillRoundRect(kQrX, kQrY, kQrBox, kQrBox, 10, kCard);
    tft.drawRoundRect(kQrX, kQrY, kQrBox, kQrBox, 10, kLine);
    // Quiet zone of ~8 px inside the box.
    tft.qrcode(link, kQrX + 8, kQrY + 8, kQrBox - 16, 2);
  }
  if (car)
    img(kRightMid - t_scan_car_w / 2, kQrY + kQrBox + 2, t_scan_car_w, t_scan_car_h, t_scan_car);
  else
    img(kRightMid - t_scan_shop_w / 2, kQrY + kQrBox + 2, t_scan_shop_w, t_scan_shop_h, t_scan_shop);
}

void drawId(const char *code, uint16_t major, uint16_t minor) {
  tft.fillRect(kQrX - 4, 206, kQrBox + 8, 20, kCard);
  char line[40];
  if (code[0])
    snprintf(line, sizeof line, "%s  %u-%u", code, major, minor);
  else
    snprintf(line, sizeof line, "%u-%u", major, minor);
  tft.setFont(&fonts::FreeSansBold9pt7b);
  tft.setTextColor(kMuted, kCard);
  tft.setTextDatum(lgfx::top_center);
  tft.drawString(line, kRightMid, 208);
  tft.setTextDatum(lgfx::top_left);
}

void drawPower(int level, int levels, int8_t dbm) {
  tft.fillRect(kLeftX, 200, 140, 28, kCard);
  for (int i = 0; i < levels; i++) {
    int h = 6 + i * 4;
    uint16_t c = i <= level ? kPink : kLine;
    tft.fillRoundRect(kLeftX + i * 11, 224 - h, 8, h, 2, c);
  }
  tft.setTextColor(kNavy, kCard);
  tft.setFont(&fonts::FreeSansBold9pt7b);
  tft.setCursor(kLeftX + levels * 11 + 8, 208);
  tft.printf("%d dBm", dbm);
}

// Rings spreading from the bunny: the signal going out. Stronger power =
// rings reach further.
void drawWave(uint32_t now, int level, int levels) {
  wave.fillScreen(kCard);
  const int cx = kWaveW / 2, cy = kWaveH / 2;
  const int minR = 34, maxR = 40 + (level + 1) * 20 / levels;
  for (int k = 0; k < 3; k++) {
    int r = minR + (int)((now / 22 + k * (maxR - minR) / 3) % (maxR - minR));
    int fade = 255 * (maxR - r) / (maxR - minR);
    uint16_t c = rgb(255 - fade * (255 - 236) / 255, 255 - fade * (255 - 106) / 255,
                     255 - fade * (255 - 140) / 255);
    wave.drawCircle(cx, cy, r, c);
    wave.drawCircle(cx, cy, r + 1, c);
  }
  // 0 1 2 3 2 1 0 ...: one step every 160 ms.
  static const uint8_t kSwing[] = {0, 1, 2, 3, 2, 1};
  const uint16_t *frame = kBunny[kSwing[(now / 160) % 6]];
  wave.startWrite();
  bunnyInto(wave, cx - kBunnyW / 2, cy - kBunnyH / 2, frame);
  wave.endWrite();
  wave.pushSprite(kWaveX, kWaveY);
  // The "live" dot blinks once a second.
  tft.fillCircle(kLeftX + 5, 188, 5, (now / 500) % 2 ? kTeal : kCard);
}

}  // namespace

void screenBegin() {
  tft.init();
  tft.setRotation(1);
  tft.setBrightness(200);
  wave.setColorDepth(16);
  wave.createSprite(kWaveW, kWaveH);
  drawFrame();
}

void screenShow(const ScreenState &s) {
  bool codeChanged = !hasShown || strcmp(s.code, shown.code) != 0;
  bool qr = codeChanged || s.car != shown.car;
  if (qr) drawQr(s.car, s.code);  // also clears the id line under it
  if (qr || s.major != shown.major || s.minor != shown.minor) drawId(s.code, s.major, s.minor);
  if (!hasShown || s.level != shown.level || s.dbm != shown.dbm) drawPower(s.level, s.levels, s.dbm);
  shown = s;
  hasShown = true;
}

void screenTick() {
  uint32_t now = millis();
  if (now - lastFrame < 40) return;  // ~25 fps
  lastFrame = now;
  drawWave(now, shown.level, shown.levels);
}
#endif
