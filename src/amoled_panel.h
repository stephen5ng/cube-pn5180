#pragma once

#ifdef AMOLED_BRICK

#include <Adafruit_GFX.h>

#include "brick_render.h"

// The brick's screen as DisplayManager sees it: a 64x64 Adafruit_GFX surface,
// so the cube's layout code runs unchanged, drawn at the AMOLED's own 480x480.
// Every fill lands on exact panel edges (brick_render.h), and text in the
// cube's letter font or the classic font is redrawn from native fonts
// (brick_fonts.h); anything else falls back to filled cube pixels.
//
// The HUB75 calls DisplayManager makes beyond Adafruit_GFX:
//   clearScreen()       blank the frame
//   flipDMABuffer()     send what changed to the panel, rotated
//   stopDMAoutput()     put the panel to sleep
//   restartDMAoutput()  wake it and re-send the whole frame
//
// The CO5300 driver (Arduino_GFX) stays in amoled_panel.cpp, because its
// gfxfont.h and colour macros collide with Adafruit_GFX's.
class AmoledPanel : public Adafruit_GFX {
 public:
  AmoledPanel() : Adafruit_GFX(CUBE_FRAME_PX, CUBE_FRAME_PX) {}

  // False when the panel or its buffers could not be set up; drawing is then
  // accepted and never shown.
  bool begin();
  // The custom font DisplayManager draws letters in, which the brick redraws
  // with its native letter font. Any other custom font is drawn in blocks.
  void setLetterFont(const GFXfont* font) { letter_font_ = font; }

  void setBrightness(uint8_t brightness);
  void clearScreen() { fillScreen(0); }
  void flipDMABuffer();
  void stopDMAoutput();
  void restartDMAoutput();

  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override;
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override;
  void fillScreen(uint16_t color) override;
  size_t write(uint8_t c) override;

 private:
  void drawClassicChar(int16_t x, int16_t y, unsigned char c, uint16_t color,
                       uint16_t bg, uint8_t size_x, uint8_t size_y);
  void drawFontChar(int16_t x, int16_t y, unsigned char c, uint16_t color,
                    uint16_t bg, uint8_t size_x, uint8_t size_y);

  const GFXfont* letter_font_ = nullptr;
  uint16_t* frame_ = nullptr;
};

#endif
