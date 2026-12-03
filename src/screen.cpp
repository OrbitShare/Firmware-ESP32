// Status screen for boards with a display (ESP32-2432S028 "CYD": 2.8" ILI9341,
// 320x240). Built only when HAS_DISPLAY is set; Thai words are pre-rendered
// images from tools/gen_assets.py because the display library has no Thai font.
#if HAS_DISPLAY
#include "screen.h"

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "screen_assets.h"

namespace {

class CydPanel : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 panel_;
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM light_;

 public:
  CydPanel() {
    auto b = bus_.config();
    b.spi_host = SPI2_HOST;  // HSPI
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.pin_sclk = 14;
    b.pin_mosi = 13;
    b.pin_miso = 12;
    b.pin_dc = 2;
    bus_.config(b);
    panel_.setBus(&bus_);

    auto p = panel_.config();
    p.pin_cs = 15;
    p.pin_rst = -1;
    p.pin_busy = -1;
    p.panel_width = 240;
    p.panel_height = 320;
    p.readable = true;
    p.bus_shared = false;
    panel_.config(p);

    auto l = light_.config();
    l.pin_bl = 21;
    l.invert = false;
    l.freq = 12000;
    l.pwm_channel = 7;
    light_.config(l);
    panel_.setLight(&light_);
    setPanel(&panel_);
  }
};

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

// Layout (landscape 320x240).
const int kWaveX = 14, kWaveY = 58, kWaveW = 150, kWaveH = 150;
const int kRightX = 172;

ScreenState shown;
bool hasShown = false;
uint32_t lastFrame = 0;

void img(int x, int y, int w, int h, const uint16_t *data) {
  tft.pushImage(x, y, w, h, data);
}

void drawFrame() {
  tft.fillScreen(kSky);
  tft.fillRoundRect(8, 8, 304, 224, 18, kCard);
  img(22, 12, t_brand_w, t_brand_h, t_brand);
  tft.drawFastHLine(22, 56, 276, kLine);
  img(kRightX, 66, t_live_w, t_live_h, t_live);
  img(kRightX, 140, t_range_w, t_range_h, t_range);
  img(kRightX, 194, t_up_w, t_up_h, t_up);
}

void drawKind(bool car) {
  tft.fillRect(100, 18, 200, 30, kCard);
  if (car)
    img(298 - t_car_w, 22, t_car_w, t_car_h, t_car);
  else
    img(298 - t_shop_w, 22, t_shop_w, t_shop_h, t_shop);
}

void drawId(uint16_t major, uint16_t minor) {
  tft.fillRect(kRightX, 92, 132, 44, kCard);
  tft.setTextColor(kNavy, kCard);
  tft.setFont(&fonts::FreeSansBold18pt7b);
  tft.setCursor(kRightX, 98);
  tft.printf("%u-%u", major, minor);
}

void drawPower(int level, int levels, int8_t dbm) {
  tft.fillRect(kRightX, 162, 136, 28, kCard);
  for (int i = 0; i < levels; i++) {
    int h = 8 + i * 4;
    uint16_t c = i <= level ? kPink : kLine;
    tft.fillRoundRect(kRightX + i * 12, 186 - h, 9, h, 2, c);
  }
  tft.setTextColor(kNavy, kCard);
  tft.setFont(&fonts::FreeSansBold9pt7b);
  tft.setCursor(kRightX + levels * 12 + 8, 170);
  tft.printf("%d dBm", dbm);
}

void drawUptime(uint32_t sec) {
  tft.setTextColor(kNavy, kCard);
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.setCursor(kRightX + t_up_w + 6, 196);
  tft.printf("%02lu:%02lu:%02lu ", (unsigned long)(sec / 3600), (unsigned long)(sec / 60 % 60),
             (unsigned long)(sec % 60));
}

// Rings spreading from the bunny: the signal going out. Stronger power =
// rings reach further.
void drawWave(uint32_t now, int level, int levels) {
  wave.fillScreen(kCard);
  const int cx = kWaveW / 2, cy = kWaveH / 2;
  const int maxR = 46 + (level + 1) * 28 / levels;
  for (int k = 0; k < 3; k++) {
    int r = 30 + (int)((now / 22 + k * (maxR - 30) / 3) % (maxR - 30));
    int fade = 255 * (maxR - r) / (maxR - 30);
    uint16_t c = wave.color565(255 - fade * (255 - 236) / 255, 255 - fade * (255 - 106) / 255,
                               255 - fade * (255 - 140) / 255);
    wave.drawCircle(cx, cy, r, c);
    wave.drawCircle(cx, cy, r + 1, c);
  }
  wave.pushImage(cx - i_bunny_w / 2, cy - i_bunny_h / 2, i_bunny_w, i_bunny_h, i_bunny,
                 (uint16_t)ASSET_KEY);
  wave.pushSprite(kWaveX, kWaveY);
  // The "live" dot blinks once a second.
  tft.fillCircle(kRightX + t_live_w + 8, 78, 5, (now / 500) % 2 ? kTeal : kCard);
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
  if (!hasShown || s.car != shown.car) drawKind(s.car);
  if (!hasShown || s.major != shown.major || s.minor != shown.minor) drawId(s.major, s.minor);
  if (!hasShown || s.level != shown.level || s.dbm != shown.dbm) drawPower(s.level, s.levels, s.dbm);
  shown = s;
  hasShown = true;
}

void screenTick() {
  uint32_t now = millis();
  if (now - lastFrame < 40) return;  // ~25 fps
  lastFrame = now;
  drawWave(now, shown.level, shown.levels);
  static uint32_t lastSec = UINT32_MAX;
  if (now / 1000 != lastSec) {
    lastSec = now / 1000;
    drawUptime(lastSec);
  }
}
#endif
