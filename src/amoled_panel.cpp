#ifdef AMOLED_BRICK

#include "amoled_panel.h"

#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <string.h>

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
// the driver's rotation-0 default. Which way up this leaves the picture on an
// upright brick is unverified.
static const uint8_t CO5300_MADCTL = 0x36;
static const uint8_t WAVESHARE_MADCTL = 0xA0;

static Arduino_DataBus* bus = nullptr;
static Arduino_CO5300* panel = nullptr;
// One band of scaled pixels, in DMA-capable internal RAM for the QSPI driver.
static uint16_t* band = nullptr;
// The frame the panel is showing, so a flip sends only the bands that changed.
static uint16_t shown[CUBE_FRAME_PX * CUBE_FRAME_PX];
static bool shown_valid = false;

bool AmoledPanel::begin() {
  bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1,
                              LCD_SDIO2, LCD_SDIO3);
  panel = new Arduino_CO5300(bus, LCD_RESET, 0, AMOLED_PANEL_PX,
                             AMOLED_PANEL_PX, 0, 0, 0, 0);
  if (!panel->begin()) {
    Serial.println("AMOLED: CO5300 begin failed");
    panel = nullptr;
    return false;
  }
  bus->beginWrite();
  bus->writeC8D8(CO5300_MADCTL, WAVESHARE_MADCTL);
  bus->endWrite();
  panel->fillScreen(0);  // the margin around the frame is never drawn again
  band = static_cast<uint16_t*>(heap_caps_malloc(
      AMOLED_BAND_PIXELS * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  if (band == nullptr) {
    Serial.println("AMOLED: no DMA memory for the band buffer");
    return false;
  }
  shown_valid = false;
  return true;
}

void AmoledPanel::setBrightness(uint8_t brightness) {
  if (panel != nullptr) panel->setBrightness(brightness);
}

void AmoledPanel::flipDMABuffer() {
  if (panel == nullptr || band == nullptr) return;
  const uint16_t* frame = getBuffer();
  const size_t band_bytes = AMOLED_BAND_SRC_ROWS * CUBE_FRAME_PX * sizeof(uint16_t);
  for (uint8_t row = 0; row < CUBE_FRAME_PX; row += AMOLED_BAND_SRC_ROWS) {
    const size_t offset = row * CUBE_FRAME_PX;
    if (shown_valid && memcmp(shown + offset, frame + offset, band_bytes) == 0) {
      continue;
    }
    scaleCubeBand(frame, row, band);
    panel->draw16bitRGBBitmap(AMOLED_MARGIN_PX, amoledBandY(row), band,
                              AMOLED_FRAME_PX, AMOLED_BAND_PX_ROWS);
    memcpy(shown + offset, frame + offset, band_bytes);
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

#endif
