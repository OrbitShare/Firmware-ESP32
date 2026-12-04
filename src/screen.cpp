// Status screen for boards with a display (ESP32-2432S028 "CYD": 2.8",
// 320x240). Built only when HAS_DISPLAY is set; Thai words are pre-rendered
// images from tools/gen_assets.py because the display library has no Thai font.
//
//  ┌ พาร์ทเนอร์ Journey           ▂▃▅▆▇ ┐
//  │  (bunny scene)      ┌──────┐       │
//  │                     │  QR  │       │
//  │ (   shop's name   ) └──────┘       │
//  │                     MOD13          │
//  └                                     ┘  (shops and cars alike)
#if HAS_DISPLAY && !SCREEN_TEST
#include "screen.h"

#include <math.h>
#include <string.h>

#include "cyd_panel.h"
#include "screen_assets.h"

namespace {

CydPanel tft;
LGFX_Sprite wave(&tft);  // the walking bunny, redrawn each frame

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
#if SCREEN_WALK
const int kWaveX = 14, kWaveY = 56, kWaveW = 146, kWaveH = 118;
#else
const int kWaveX = 14, kWaveY = 54, kWaveW = 146, kWaveH = 122;
#endif
const int kRightMid = 236;  // centre of the QR column

ScreenState shown;
bool hasShown = false;
uint32_t lastFrame = 0;

// Asset pixels are plain RGB565 (high byte first in the value). A bare
// uint16_t pointer would be read byte-swapped, which broke the pictures.
void img(int x, int y, int w, int h, const uint16_t *data) {
  tft.pushImage(x, y, w, h, (const lgfx::rgb565_t *)data);
}

// The walking bunny (85 px tall): 6 walk frames facing right, drawn mirrored
// to face left, and 4 frames facing the viewer, waving the flag. One canvas,
// body centred, so switching between them does not jump.
const uint16_t *const kWalk[] = {i_walk0, i_walk1, i_walk2, i_walk3, i_walk4, i_walk5};
const uint16_t *const kFlag[] = {i_flag0, i_flag1, i_flag2, i_flag3};
const int kWalkW = i_walk0_w, kWalkH = i_walk0_h;

// Draw a frame, skipping the transparent key pixels; `flip` mirrors it.
// Pixels outside the sprite are clipped, so the empty canvas edges may hang over.
void keyedInto(LGFX_Sprite &s, int x0, int y0, int w, int h, const uint16_t *p, bool flip) {
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++, p++)
      if (*p != ASSET_KEY) s.writePixel(x0 + (flip ? w - 1 - x : x), y0 + y, *p);
}
void walkerInto(LGFX_Sprite &s, int x0, int y0, const uint16_t *p, bool flip) {
  keyedInto(s, x0, y0, kWalkW, kWalkH, p, flip);
}

void drawFrame() {
  tft.fillScreen(kSky);
  tft.fillRoundRect(8, 8, 304, 224, 18, kCard);
  img(20, 13, t_partner_w, t_partner_h, t_partner);
  img(20 + t_partner_w + 3, 13, t_journey_w, t_journey_h, t_journey);
  tft.drawFastHLine(20, 50, 280, kLine);
}

// Right column: the QR in a white box, then the partner code under it, the
// same for shops and cars.
// Links are the ones the BOF prints on stickers (visitQrLink / partnerQrLink):
// https, so a phone camera opens the app, or the store when it has no app.
void drawRight(bool car, const char *code) {
  // Clear the column, but stay off the card's rounded bottom-right corner
  // (radius 18): a full rectangle squared it off.
  tft.fillRect(kRightMid - 76, 52, 152, 160, kCard);
  tft.fillRect(kRightMid - 76, 212, 134, 19, kCard);
  const int box = 146;
  const int x = kRightMid - box / 2, y = 56;
  tft.drawRoundRect(x, y, box, box, 10, kLine);
  if (!code[0]) {
    img(kRightMid - t_nocode_w / 2, y + box / 2 - 10, t_nocode_w, t_nocode_h, t_nocode);
  } else {
    char link[64];
    snprintf(link, sizeof link, "https://journey.orbitshare.co/%s/%s", car ? "partner" : "visit", code);
    tft.qrcode(link, x + 8, y + 8, box - 16, 2);  // ~8 px quiet zone
  }
  if (!code[0]) return;
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.setTextColor(kNavy, kCard);
  tft.setTextDatum(lgfx::top_center);
  tft.drawString(code, kRightMid, y + box + 6);
  tft.setTextDatum(lgfx::top_left);
}

// The signal in the header's right corner: one bar per power level.
const uint16_t *const kBars[] = {i_bars1, i_bars2, i_bars3, i_bars4, i_bars5};
const int kBarsX = 300 - i_bars1_w, kBarsY = 18;

void drawPower(int level) {
  img(kBarsX, kBarsY, i_bars1_w, i_bars1_h, kBars[constrain(level, 0, 4)]);
}

// The ribbon under the bunny: the partner's own name, or for a unit that has
// none yet "ร้านพาร์ทเนอร์" (shop) / its code (car).
void drawName(bool car, const char *code, const uint8_t *name) {
  const int x = 18, y = 182, w = 138, h = 44;
  tft.fillRoundRect(x, y, w, h, 12, kPink);
  if (!name && car) {
    tft.setFont(&fonts::FreeSansBold12pt7b);
    tft.setTextColor(kCard, kPink);
    tft.setTextDatum(lgfx::middle_center);
    tft.drawString(code[0] ? code : "Journey", x + w / 2, y + h / 2);
    tft.setTextDatum(lgfx::top_left);
    return;
  }
  const uint8_t *m = name ? name : m_shop;
  // Blend white over the ribbon's pink by each pixel's coverage.
  for (int i = 0; i < kNameW * kNameH; i++) {
    const int a = i % 2 ? m[i / 2] & 0x0F : m[i / 2] >> 4;
    if (!a) continue;
    const uint16_t c = rgb(236 + (255 - 236) * a / 15, 106 + (255 - 106) * a / 15,
                           140 + (255 - 140) * a / 15);
    tft.drawPixel(x + 4 + i % kNameW, y + 2 + i / kNameW, c);
  }
}

#if !SCREEN_WALK
// The scene matches the partner: a car gets the van, a shop (restaurant,
// guesthouse) the counter. Both have the bunny facing the viewer, waving.

// Car: the bunny leans out of the van's window and waves at the viewer
// while the van drives right along a road that never ends.
const uint16_t *const kCar[] = {i_car0, i_car1, i_car2, i_car3};
const uint16_t *const kWheel[] = {i_wheel0, i_wheel1, i_wheel2, i_wheel3};
const uint16_t kRoad = rgb(196, 202, 214);
const uint16_t kHill = rgb(222, 243, 226);
const uint16_t kLeaf = rgb(150, 206, 146);
const uint16_t kTrunk = rgb(176, 132, 96);
const uint16_t kCloud = rgb(228, 240, 252);

// x of a thing scrolling left at `speed` px/s, wrapping every `period` px.
int scroll(uint32_t now, float speed, int period, int offset) {
  int x = offset - (int)(now * speed / 1000.0f) % period;
  return x < -period / 2 ? x + period : x;
}

void drawVan(uint32_t now) {
  const int roadTop = kWaveH - 12;
  wave.fillScreen(kCard);
  wave.startWrite();
  // Far away: clouds and hills drift slowly.
  for (int i = 0; i < 2; i++) {
    int x = scroll(now, 6, 200, 30 + i * 100);
    int y = 14 + i * 16;
    wave.fillCircle(x, y, 7, kCloud);
    wave.fillCircle(x + 9, y - 3, 9, kCloud);
    wave.fillCircle(x + 19, y, 7, kCloud);
  }
  for (int i = 0; i < 3; i++) {
    int x = scroll(now, 12, 210, 20 + i * 70);
    wave.fillCircle(x, roadTop + 26, 40, kHill);
  }
  // Roadside trees pass by.
  for (int i = 0; i < 3; i++) {
    int x = scroll(now, 34, 180, 10 + i * 60);
    wave.fillRect(x - 1, roadTop - 10, 3, 10, kTrunk);
    wave.fillCircle(x, roadTop - 14, 7, kLeaf);
  }
  // The road, its middle line rushing by.
  wave.fillRect(0, roadTop, kWaveW, kWaveH - roadTop, kRoad);
  for (int i = 0; i < 6; i++) {
    int x = scroll(now, 70, 168, i * 28);
    wave.fillRect(x, roadTop + 5, 14, 2, kCard);
  }
  // The van bobs a little and its wheels turn.
  static const uint8_t kSwing[] = {0, 1, 2, 3, 2, 1};
  const uint16_t *car = kCar[kSwing[(now / 150) % 6]];
  const int cx = (kWaveW - i_car0_w) / 2;
  const int cy = roadTop + 1 - (i_wheel_at[0][1] + i_wheel0_h / 2);
  const int bob = (now / 180) % 2;
  keyedInto(wave, cx, cy - bob, i_car0_w, i_car0_h, car, false);
  const uint16_t *wheel = kWheel[(now / 45) % 4];
  for (auto &at : i_wheel_at)
    keyedInto(wave, cx + at[0] - i_wheel0_w / 2, cy + at[1] - i_wheel0_h / 2, i_wheel0_w, i_wheel0_h,
              wheel, false);
  wave.endWrite();
  wave.pushSprite(kWaveX, kWaveY);
}
// Shop: the bunny sits behind the counter under a striped awning and waves;
// fairy lights twinkle, the cup steams and now and then the bell dings.
const uint16_t *const kDesk[] = {i_desk0, i_desk1, i_desk2, i_desk3};
const uint16_t kAwning = rgb(248, 196, 208);
const uint16_t kWall = rgb(255, 248, 240);
const uint16_t kSteam = rgb(214, 220, 230);
const uint16_t kGold = rgb(246, 196, 72);
const uint16_t kMint = rgb(150, 214, 190);

void drawCounter(uint32_t now) {
  const int dx = (kWaveW - i_desk0_w) / 2, dy = kWaveH - i_desk0_h - 2;
  wave.fillScreen(kCard);
  wave.startWrite();
  wave.fillRect(0, 14, kWaveW, kWaveH - 14, kWall);
  // Awning: pink and white stripes with a scalloped edge.
  for (int i = 0; i * 12 < kWaveW; i++) {
    uint16_t c = i % 2 ? kCard : kAwning;
    wave.fillRect(i * 12, 0, 12, 12, c);
    wave.fillCircle(i * 12 + 6, 12, 6, c);
  }
  // Fairy lights hanging under it, twinkling in turn.
  const uint16_t lights[] = {kPink, kGold, kMint};
  for (int i = 0; i < 9; i++) {
    int x = 8 + i * 16, y = 24 + (i % 2) * 3;
    bool on = (i + now / 350) % 3 != 0;
    wave.fillCircle(x, y, on ? 3 : 2, on ? lights[i % 3] : kLine);
  }
  // The bunny waves (counter drawn with it).
  static const uint8_t kSwing[] = {0, 1, 2, 3, 2, 1};
  keyedInto(wave, dx, dy, i_desk0_w, i_desk0_h, kDesk[kSwing[(now / 150) % 6]], false);
  // Steam rises from the cup: three puffs, one after another.
  for (int k = 0; k < 3; k++) {
    float t = ((now + k * 600) % 1800) / 1800.0f;
    if (t > 0.85f) continue;
    int x = dx + i_cup_at[0] + (int)(2.5f * sinf(t * 9 + k));
    int y = dy + i_cup_at[1] - 3 - (int)(t * 20);
    wave.fillCircle(x, y, 2 + (int)(t * 2), kSteam);
  }
  // Ding! every few seconds: little gold lines round the bell.
  if (now % 4000 < 500) {
    const int bx = dx + i_bell_at[0], by = dy + i_bell_at[1] - 2;
    wave.drawLine(bx, by - 4, bx, by - 8, kGold);
    wave.drawLine(bx - 4, by - 2, bx - 8, by - 5, kGold);
    wave.drawLine(bx + 4, by - 2, bx + 8, by - 5, kGold);
  }
  wave.endWrite();
  wave.pushSprite(kWaveX, kWaveY);
}

void drawWave(uint32_t now) {
  if (shown.car)
    drawVan(now);
  else
    drawCounter(now);
}
#else
// The bunny's little routine: walk to the middle, wave the flag, walk on
// to the edge, stop, turn round, and the same the other way.
enum class Act { Walk, Wave, Rest };

void drawWave(uint32_t now) {
  static const float kLeft = -10, kRight = kWaveW - kWalkW + 10;
  static const float kMid = (kLeft + kRight) / 2;
  static const float kSpeed = 0.026f;  // px per ms (~26 px a second)
  static float x = kLeft;
  static int dir = 1;                  // 1 = right, -1 = left
  static Act act = Act::Walk;
  static bool waved = false;           // waved in the middle on this pass
  static uint32_t last = 0, until = 0, actStart = 0;
  const uint32_t dt = last ? now - last : 0;
  last = now;

  if (act == Act::Walk) {
    x += dir * kSpeed * dt;
    bool pastMid = dir > 0 ? x >= kMid : x <= kMid;
    if (!waved && pastMid) {
      x = kMid;
      act = Act::Wave;
      actStart = now;
      until = now + 2600;
      waved = true;
    } else if (dir > 0 ? x >= kRight : x <= kLeft) {
      x = dir > 0 ? kRight : kLeft;
      act = Act::Rest;
      actStart = now;
      until = now + 900;
    }
  } else if (now >= until) {
    if (act == Act::Rest) {  // turn round at the edge
      dir = -dir;
      waved = false;
    }
    act = Act::Walk;
    actStart = now;
  }

  const uint16_t *frame;
  if (act == Act::Walk) {
    frame = kWalk[((now - actStart) / 110) % 6];
  } else if (act == Act::Wave) {
    static const uint8_t kSwing[] = {0, 1, 2, 3, 2, 1};
    frame = kFlag[kSwing[((now - actStart) / 130) % 6]];
  } else {
    frame = kWalk[0];
  }

  wave.fillScreen(kCard);
  wave.startWrite();
  // The wave frames face the viewer, so they are never mirrored.
  walkerInto(wave, (int)(x + 0.5f), kWaveH - kWalkH - 6, frame, act != Act::Wave && dir < 0);
  wave.endWrite();
  wave.pushSprite(kWaveX, kWaveY);
}
#endif  // !SCREEN_WALK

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
  if (qr) drawRight(s.car, s.code);
  if (!hasShown || s.level != shown.level) drawPower(s.level);
  if (qr || s.nameVersion != shown.nameVersion) drawName(s.car, s.code, s.name);
  shown = s;
  hasShown = true;
}

void screenTick() {
  uint32_t now = millis();
  if (now - lastFrame < 40) return;  // ~25 fps
  lastFrame = now;
  drawWave(now);
}
#endif
