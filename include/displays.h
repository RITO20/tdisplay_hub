// LovyanGFX setup for both screens.
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "pins.h"

// This module has long and short axis swapped, so toggle the MV bit.
struct Panel_Hub28 : public lgfx::Panel_ILI9341 {
 protected:
  uint8_t getMadCtl(uint8_t r) const override {
    return lgfx::Panel_ILI9341::getMadCtl(r) ^ MAD_MV;
  }
};

// 2.8" 240x320 ILI9341 + XPT2046 touch
class ExtDisplay : public lgfx::LGFX_Device {
  lgfx::Bus_SPI       _bus;
  Panel_Hub28         _panel;
  lgfx::Touch_XPT2046 _touch;

 public:
  ExtDisplay() {
    {
      auto c = _bus.config();
      c.spi_host    = HSPI_HOST;
      c.spi_mode    = 0;
      c.freq_write  = 20000000;  // jumper wires. Try 40000000 when it works
      c.freq_read   = 8000000;
      c.spi_3wire   = false;
      c.use_lock    = true;
      c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk    = EXT_SCK;
      c.pin_mosi    = EXT_MOSI;
      c.pin_miso    = EXT_MISO;
      c.pin_dc      = EXT_DC;
      _bus.config(c);
      _panel.setBus(&_bus);
    }
    {
      auto c = _panel.config();
      c.pin_cs       = EXT_CS;
      c.pin_rst      = EXT_RST;
      c.pin_busy     = -1;
      c.panel_width  = 240;
      c.panel_height = 320;
      c.readable     = false;  // SDO not wired
      c.invert       = false;  // true if black shows as white
      c.rgb_order    = true;   // red and blue were swapped
      c.bus_shared   = true;   // touch is on the same bus
      _panel.config(c);
    }
    {
      auto c = _touch.config();
      c.x_min = 300;  c.x_max = 3900;
      c.y_min = 300;  c.y_max = 3900;
      c.pin_int    = -1;  // polled, so touch works even if T_IRQ is loose
      c.bus_shared = true;
      c.spi_host   = HSPI_HOST;
      c.freq       = 1000000;
      c.pin_sclk   = EXT_SCK;
      c.pin_mosi   = EXT_MOSI;
      c.pin_miso   = EXT_MISO;
      c.pin_cs     = TOUCH_CS;
      _touch.config(c);
      _panel.setTouch(&_touch);
    }
    setPanel(&_panel);
  }
};

// Built-in 1.14" 135x240 ST7789
class IntDisplay : public lgfx::LGFX_Device {
  lgfx::Bus_SPI      _bus;
  lgfx::Panel_ST7789 _panel;
  lgfx::Light_PWM    _light;

 public:
  IntDisplay() {
    {
      auto c = _bus.config();
      c.spi_host    = VSPI_HOST;
      c.spi_mode    = 0;
      c.freq_write  = 40000000;
      c.spi_3wire   = false;
      c.use_lock    = true;
      c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk    = INT_SCK;
      c.pin_mosi    = INT_MOSI;
      c.pin_miso    = -1;
      c.pin_dc      = INT_DC;
      _bus.config(c);
      _panel.setBus(&_bus);
    }
    {
      auto c = _panel.config();
      c.pin_cs       = INT_CS;
      c.pin_rst      = INT_RST;
      c.pin_busy     = -1;
      c.panel_width  = 135;
      c.panel_height = 240;
      c.offset_x     = 52;
      c.offset_y     = 40;
      c.readable     = false;
      c.invert       = true;
      c.bus_shared   = false;
      _panel.config(c);
    }
    {
      auto c = _light.config();
      c.pin_bl      = INT_BL;
      c.invert      = false;
      c.freq        = 12000;
      c.pwm_channel = 7;
      _light.config(c);
      _panel.setLight(&_light);
    }
    setPanel(&_panel);
  }
};
