// Display check for a new CYD board (env cyd-test): BOOT steps through the 8
// rotations (4-7 are mirrored). The screen shows the rotation number, an arrow
// that should point right, and the bunny drawn with both byte orders: A and B.
// Note which rotation reads normally and which bunny looks right.
#if SCREEN_TEST
#include <Arduino.h>

#include "cyd_panel.h"
#include "screen_assets.h"

namespace {
CydPanel tft;
int rotation = 1;

void draw() {
  tft.setRotation(rotation);
  tft.fillScreen(TFT_WHITE);
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  tft.setFont(&fonts::FreeSansBold18pt7b);
  tft.setCursor(10, 8);
  tft.printf("ROT %d", rotation);
  tft.setFont(&fonts::FreeSansBold12pt7b);
  tft.setCursor(150, 14);
  tft.print("ABC 123 ->");
  // Colour bars: red, green, blue.
  tft.fillRect(10, 50, 60, 20, TFT_RED);
  tft.fillRect(75, 50, 60, 20, TFT_GREEN);
  tft.fillRect(140, 50, 60, 20, TFT_BLUE);
  tft.setFont(&fonts::FreeSansBold9pt7b);
  tft.setCursor(205, 54);
  tft.print("R G B");
  // The same bunny, two byte orders.
  const int y = 80;
  tft.pushImage(10, y, i_bunny0_w, i_bunny0_h, (const lgfx::rgb565_t *)i_bunny0, (uint16_t)ASSET_KEY);
  tft.setFont(&fonts::FreeSansBold12pt7b);
  tft.setCursor(60, y + i_bunny0_h + 4);
  tft.print("A");
  // A border on the very edge: all four sides must show.
  tft.drawRect(0, 0, tft.width(), tft.height(), TFT_MAGENTA);
  tft.drawRect(1, 1, tft.width() - 2, tft.height() - 2, TFT_MAGENTA);
  tft.setFont(&fonts::Font2);
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  tft.setCursor(tft.width() - 70, tft.height() - 18);
  tft.printf("%dx%d", tft.width(), tft.height());
  Serial.printf("rotation=%d %dx%d\n", rotation, tft.width(), tft.height());
}
}  // namespace

void setup() {
  Serial.begin(115200);
  pinMode(0, INPUT_PULLUP);
  tft.init();
  tft.setBrightness(200);
  draw();
}

void loop() {
  static bool was = false;
  bool down = digitalRead(0) == LOW;
  if (!down && was) {
    rotation = (rotation + 1) % 8;
    draw();
  }
  was = down;
  delay(30);
}
#endif
