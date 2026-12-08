#pragma once

#ifdef AMOLED_BRICK

#include <Adafruit_GFX.h>

#include "amoled_scale.h"

// The brick's screen as DisplayManager sees it. DisplayManager draws into this
// 64x64 canvas exactly as it draws into a cube's HUB75 panel, and the four
// HUB75 calls it makes beyond Adafruit_GFX land on the brick's CO5300 AMOLED:
//
//   clearScreen()       blank the canvas
//   flipDMABuffer()     show the canvas, scaled up (amoled_scale.h)
//   stopDMAoutput()     put the panel to sleep
//   restartDMAoutput()  wake it and re-send the whole canvas
//
// The CO5300 driver (Arduino_GFX) is confined to amoled_panel.cpp, because its
// gfxfont.h and colour macros collide with Adafruit_GFX's.
class AmoledPanel : public GFXcanvas16 {
 public:
  AmoledPanel() : GFXcanvas16(CUBE_FRAME_PX, CUBE_FRAME_PX) {}

  // False when the panel or its transfer buffer could not be set up; the
  // canvas still accepts drawing, it is just never shown.
  bool begin();
  void setBrightness(uint8_t brightness);
  void clearScreen() { fillScreen(0); }
  void flipDMABuffer();
  void stopDMAoutput();
  void restartDMAoutput();
};

#endif
