#pragma once
// The 2.8" CYD display (ILI9341 on HSPI, backlight GPIO21).
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#ifndef CYD_SPI_HZ
#define CYD_SPI_HZ 27000000
#endif
#ifndef CYD_INVERT
#define CYD_INVERT 0
#endif
// Later CYD batches use an ST7789 panel with blue and red swapped (BGR).
#ifndef CYD_ST7789
#define CYD_ST7789 1
#endif
#ifndef CYD_BGR
#define CYD_BGR 1
#endif

class CydPanel : public lgfx::LGFX_Device {
#if CYD_ST7789
  lgfx::Panel_ST7789 panel_;
#else
  lgfx::Panel_ILI9341 panel_;
#endif
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM light_;

 public:
  CydPanel() {
    auto b = bus_.config();
    b.spi_host = SPI2_HOST;  // HSPI
    b.spi_mode = 0;
    b.freq_write = CYD_SPI_HZ;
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
    p.invert = CYD_INVERT;
    p.rgb_order = CYD_BGR;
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

