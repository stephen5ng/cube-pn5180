#ifdef AMOLED_BRICK

#include "amoled_panel.h"

#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <string.h>

#include "brick_fonts.h"

// Waveshare ESP32-S3-Touch-AMOLED-2.16: a 480x480 CO5300 on QSPI. Pins from
// Waveshare's examples/arduino/libraries/Mylibrary/pin_config.h
// (github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16), matching the board
// wiki at docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.16.
static const int8_t LCD_CS = 12;
static const int8_t LCD_SCLK = 38;
static const int8_t LCD_SDIO0 = 4;
static const int8_t LCD_SDIO1 = 5;
static const int8_t LCD_SDIO2 = 6;
static const int8_t LCD_SDIO3 = 7;
static const int8_t LCD_RESET = 39;

// Scan direction Waveshare's examples write straight after begin(), replacing
// the driver's rotation-0 default.
static const uint8_t CO5300_MADCTL = 0x36;
static const uint8_t WAVESHARE_MADCTL = 0xA0;
// The picture turns this many quarter turns clockwise from where 0xA0 puts
// it, on top of the cube's own slot rotation, to stand upright on a brick.
static const uint8_t BRICK_QUARTER_TURNS_CW = 1;

static Arduino_DataBus* bus = nullptr;
static Arduino_CO5300* panel = nullptr;
// One band of panel rows, in DMA-capable internal RAM for the QSPI driver.
static uint16_t* band = nullptr;
// What the panel is showing, so a flip sends only the bands that changed.
static uint16_t* shown = nullptr;
static bool shown_valid = false;

static const BrickFont* monoFontForSize(uint8_t size) {
  switch (size) {
    case 1: return &BRICK_FONT_MONO_1;
    case 2: return &BRICK_FONT_MONO_2;
    case 4: return &BRICK_FONT_MONO_4;
    default: return nullptr;
  }
}

bool AmoledPanel::begin() {
  const size_t frame_bytes = BRICK_PX * BRICK_PX * sizeof(uint16_t);
  frame_ = static_cast<uint16_t*>(heap_caps_calloc(1, frame_bytes, MALLOC_CAP_SPIRAM));
  shown = static_cast<uint16_t*>(heap_caps_malloc(frame_bytes, MALLOC_CAP_SPIRAM));
  band = static_cast<uint16_t*>(heap_caps_malloc(
      BRICK_BAND_PIXELS * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  if (frame_ == nullptr || shown == nullptr || band == nullptr) {
    Serial.println("AMOLED: no memory for the frame buffers");
    return false;
  }
  bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1,
                              LCD_SDIO2, LCD_SDIO3);
  panel = new Arduino_CO5300(bus, LCD_RESET, 0, BRICK_PX, BRICK_PX, 0, 0, 0, 0);
  if (!panel->begin()) {
    Serial.println("AMOLED: CO5300 begin failed");
    panel = nullptr;
    return false;
  }
  bus->beginWrite();
  bus->writeC8D8(CO5300_MADCTL, WAVESHARE_MADCTL);
  bus->endWrite();
  shown_valid = false;
  return true;
}

void AmoledPanel::setBrightness(uint8_t brightness) {
  if (panel != nullptr) panel->setBrightness(brightness);
}

void AmoledPanel::flipDMABuffer() {
  if (panel == nullptr) return;
  const uint8_t turns = (getRotation() + BRICK_QUARTER_TURNS_CW) & 3;
  const size_t band_bytes = BRICK_BAND_PIXELS * sizeof(uint16_t);
  for (int32_t row = 0; row < BRICK_PX; row += BRICK_BAND_ROWS) {
    brickGatherBand(frame_, turns, row, band);
    uint16_t* previous = shown + row * BRICK_PX;
    if (shown_valid && memcmp(previous, band, band_bytes) == 0) continue;
    panel->draw16bitRGBBitmap(0, row, band, BRICK_PX, BRICK_BAND_ROWS);
    memcpy(previous, band, band_bytes);
  }
  shown_valid = true;
}

void AmoledPanel::stopDMAoutput() {
  if (panel != nullptr) panel->displayOff();
}

void AmoledPanel::restartDMAoutput() {
  if (panel == nullptr) return;
  panel->displayOn();
  shown_valid = false;
}

// Rotation is applied when the frame is sent (flipDMABuffer), so drawing
// works in unrotated cube coordinates; the 64x64 square never swaps sides.
void AmoledPanel::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if (frame_ == nullptr || x < 0 || y < 0 || x >= _width || y >= _height) return;
  brickFillCubeRect(frame_, x, y, 1, 1, color);
}

void AmoledPanel::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (frame_ == nullptr) return;
  brickFillCubeRect(frame_, x, y, w, h, color);
}

void AmoledPanel::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
  fillRect(x, y, w, 1, color);
}

void AmoledPanel::drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
  fillRect(x, y, 1, h, color);
}

void AmoledPanel::fillScreen(uint16_t color) {
  if (frame_ == nullptr) return;
  brickFillRect(frame_, 0, 0, BRICK_PX, BRICK_PX, color);
}

// Adafruit_GFX::write(), with drawChar() swapped for the native renderers.
// The cursor still moves, and wraps, in cube pixels by the cube fonts'
// metrics, so text lands where it lands on a cube.
size_t AmoledPanel::write(uint8_t c) {
  if (!gfxFont) {
    if (c == '\n') {
      cursor_x = 0;
      cursor_y += textsize_y * 8;
    } else if (c != '\r') {
      if (wrap && ((cursor_x + textsize_x * 6) > _width)) {
        cursor_x = 0;
        cursor_y += textsize_y * 8;
      }
      drawClassicChar(cursor_x, cursor_y, c, textcolor, textbgcolor, textsize_x, textsize_y);
      cursor_x += textsize_x * 6;
    }
    return 1;
  }
  if (c == '\n') {
    cursor_x = 0;
    cursor_y += (int16_t)textsize_y * gfxFont->yAdvance;
  } else if (c != '\r') {
    if (c >= gfxFont->first && c <= gfxFont->last) {
      const GFXglyph* glyph = &gfxFont->glyph[c - gfxFont->first];
      if (glyph->width > 0 && glyph->height > 0) {
        const int16_t xo = glyph->xOffset;
        if (wrap && ((cursor_x + textsize_x * (xo + glyph->width)) > _width)) {
          cursor_x = 0;
          cursor_y += (int16_t)textsize_y * gfxFont->yAdvance;
        }
        drawFontChar(cursor_x, cursor_y, c, textcolor, textbgcolor, textsize_x, textsize_y);
      }
      cursor_x += glyph->xAdvance * (int16_t)textsize_x;
    }
  }
  return 1;
}

// The classic font's 6x8 cell with the glyph's baseline after its seventh row;
// an opaque background fills the whole cell, as on a cube.
void AmoledPanel::drawClassicChar(int16_t x, int16_t y, unsigned char c, uint16_t color,
                                  uint16_t bg, uint8_t size_x, uint8_t size_y) {
  const BrickFont* font = size_x == size_y ? monoFontForSize(size_x) : nullptr;
  if (frame_ == nullptr || font == nullptr || !brickFontHas(*font, c)) {
    drawChar(x, y, c, color, bg, size_x, size_y);
    return;
  }
  if (bg != color) brickFillCubeRect(frame_, x, y, 6 * size_x, 8 * size_y, bg);
  brickDrawGlyph(frame_, *font, c, brickEdge(x), brickEdge(y + 7 * size_y), color);
}

// Custom fonts put the cursor on the baseline; like Adafruit_GFX, they draw
// ink only.
void AmoledPanel::drawFontChar(int16_t x, int16_t y, unsigned char c, uint16_t color,
                               uint16_t bg, uint8_t size_x, uint8_t size_y) {
  if (frame_ == nullptr || gfxFont != letter_font_ || size_x != 1 || size_y != 1 ||
      !brickDrawGlyph(frame_, BRICK_FONT_LETTER, c, brickEdge(x), brickEdge(y), color)) {
    drawChar(x, y, c, color, bg, size_x, size_y);
  }
}

#endif
