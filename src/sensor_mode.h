#pragma once

#include <stddef.h>
#include <stdint.h>

// Which neighbour sensor a board carries, chosen when the board is flashed. NFC
// and magnets share the PN5180 connector, so a cube has exactly one of them.
// NONE is a board that senses nothing: something else -- the robot gantry, for
// its bricks -- reports where it stands.
enum SensorMode {
  SENSOR_MODE_NFC = 1,
  SENSOR_MODE_MAGNETS = 2,
  SENSOR_MODE_NONE = 3,
};

// The retained cube/{id}/sensor_mode value.
inline const char* sensorModeName(SensorMode mode) {
  switch (mode) {
    case SENSOR_MODE_MAGNETS: return "magnets";
    case SENSOR_MODE_NONE:    return "none";
    case SENSOR_MODE_NFC:
    default:                  return "nfc";
  }
}
