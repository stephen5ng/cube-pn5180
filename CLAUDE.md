# Claude Code Development Notes

## Development Workflow Requirements

### After Major Feature Additions
**ALWAYS** perform both steps in this order:

1. **Run Tests First**
   ```bash
   ~/.platformio/penv/bin/platformio test -e native
   ```
   - Verify all existing functionality still works
   - Catch logic errors and regressions
   - Ensure utility functions are working correctly
   - Validate the production table: `python3 tools/validate_mac_table.py`

2. **Test Compilation Second**
   ```bash
   ~/.platformio/penv/bin/platformio run -e v6
   ```
   Environments are `v6`, `v6_with_hall_analog`, `v6_battery`, `v8` (hall +
   battery sense, for the v8.0 board), `amoled_brick` (the robot gantry's
   display-only Waveshare ESP32-S3-Touch-AMOLED-2.16; see `AMOLED_BRICK` in
   `src/main.cpp` and `src/amoled_panel.cpp`) and `native` —
   there is no `esp32dev` environment (`esp32dev` is the *board*, set inside
   `[env:v6]`). `v6` is what the Pi builds for production and the default for
   a bare `pio run`. The v1 socket board is retired and its environment and
   pin mapping are gone; every build drives the GPIO5 panel switch.
   - Verify code compiles for target hardware
   - Catch syntax errors, missing declarations, type mismatches
   - Ensure memory usage is within acceptable limits

### Why Both Are Important
- **Tests**: Verify functional correctness of the logic
- **Compilation**: Verify the code can actually be deployed to hardware
- **Order matters**: Tests are faster and catch logic issues first

### Common Issues to Watch For
- Function declaration order (forward declarations needed)
- Integer overflow in timer calculations (use proper data types)
- Missing include files or function definitions
- Array bounds checking for MAC address lookups
- Memory usage staying within ESP32 limits

## Git Commit Guidelines

**Commit granularity:** Each commit should be at **feature-level**, not by file type.
- One feature = one commit (even if it touches firmware, build config, scripts)
- Example: "Add Hall sensor support" (not separate commits for firmware, build env, flash script)
- Exception: Refactoring/cleanup = separate commit from feature additions
- Aim for commits that explain *what changed and why*, not individual file changes

## Project Structure
- `src/main.cpp` - Main ESP32 application code
- `src/cube_utilities.cpp/.h` - Utility functions for MAC/NFC handling
- `test/test_native/` - Native unit tests for utility functions
- `lib/EspMQTTClient/` - Vendored as a **git submodule**. A fresh clone or a new
  git worktree has it empty and the build fails on `EspMQTTClient.h not found`;
  run `git submodule update --init --recursive` there first. `src/secrets.h` is
  gitignored, so a new worktree needs a copy of it too
- `tools/` - Cube management: `flash_cubes.sh`, `flash_cube_wired.sh`,
  `replace_chip.sh`, `reboot.sh`, `wake.sh`, `sleep.sh`, `diag_cubes.sh`,
  diagnostics
- `tools/cube_table.py` - **the only thing that parses the MAC table.** It
  generates `config/cube_table.json`, which every other tool reads. Five
  separate regexes over `cube_utilities.cpp` used to exist, and three broke
  silently when the table changed shape. Add a consumer of the JSON, never a
  second parser; `validate_mac_table.py` fails the build if the two disagree
  or the artifact is stale
- `docs/` - Planning docs, hardware debugging notes, analysis write-ups
- `config/cube_board_versions.txt` - Maps MAC address to the PlatformIO build
  environment used to flash that board (`v6` / `v6_with_hall_analog` /
  `v6_battery` / `v8`); read by flashing/diagnostic scripts
- `config/cube_table.json` - Generated from the compiled MAC table: each
  board's static-IP octet and panel wiring. Do not hand-edit; run
  `tools/cube_table.py write`
- Sleep mode wakes on GPIO 0, the boot button (`SLEEP_PIN`, `src/main.cpp`). GPIO 5 is `POWER_SWITCH_PIN`, the HUB75 power gate — see the sleep-mode section below
- MAC address table determines cube configuration and RGB pin assignments

## Network Environment
- **MQTT Broker**: `192.168.8.247` (NOT localhost)
- **Cube IP Mapping**: firmware assigns each MAC its own static-IP octet
  (`findCubeIpOctet`): primary-set MACs get `192.168.8.{20+N}`, backup-set
  MACs `192.168.8.{40+N}`. A cube's address therefore depends on which
  physical board holds the slot, and nine boards sit at `.41`–`.49` where no
  arithmetic on a slot number reaches them. Resolve an address from the
  retained assignments and `config/cube_table.json` (as
  `tools/flash_cubes.sh` does) rather than assuming `20+N`.
- **Python Game Directory**: `/Users/stephenng/programming/blockwords/cubes/`
  - This is where responsiveness tests and main game code are located
  - NOT the PlatformIO project directory

## MQTT Testing Commands
```bash
# Test cube connectivity (using correct broker)
mosquitto_pub -h 192.168.8.247 -t "cube/1/ping" -m "test"
mosquitto_sub -h 192.168.8.247 -t "cube/1/echo" -C 1

# Monitor cube topics
mosquitto_sub -h 192.168.8.247 -t "cube/1/#" -v

# Run responsiveness tests (from correct directory)
cd /Users/stephenng/programming/blockwords/cubes
MQTT_SERVER=192.168.8.247 python3 test_cube_responsiveness.py stress_0.1
```

## Performance Optimization History

### Current Status: NEAR-OPTIMAL ✅
The ESP32 firmware has been optimized to achieve **99.7% of theoretical maximum MQTT responsiveness**:

- **30 FPS Display Throttling**: Major optimization - throttles `animate()` and `updateDisplay()` to 30 FPS
- **QoS 0 MQTT**: Fire-and-forget messaging reduces broker overhead
- **Border Message Filtering**: Identified as primary bottleneck (99% improvement when filtered)

### Tested and REJECTED Approaches:
1. **ESP32-side Message Deduplication**: Instrumentation showed 66% duplicate messages, but deduplication overhead (2ms+ per message) would exceed the benefit.
2. **Complex Performance Instrumentation**: Simple solutions (30 FPS throttling) were more effective than complex measurement systems.

### Recommended Future Optimizations:
- **Python-side message reduction**: Filter duplicates before sending (more efficient on powerful host)
- **Smarter border logic**: Only send border updates when borders actually change
- **Message batching**: Combine multiple updates into single messages

### Key Insight:
When bottleneck is message volume, **reduce message count at source** rather than trying to process high volume more efficiently on constrained ESP32 hardware.

## Latest Optimization: Consolidated Border Messaging ✅

**Date**: August 2025  
**Status**: DEPLOYED and VERIFIED

### Implementation:
- **New Protocol**: `"NSW:0xF800"` format consolidates multiple border directions with single color
- **ESP32 Firmware**: Added `handleConsolidatedBorderCommand()` with N/S/E/W direction parsing  
- **Python Game**: `src/hardware/cubes_to_game/` uses consolidated messaging for word borders and clearing
- **Sole protocol**: the per-side topics it replaced were removed once nothing published them

### Protocol Examples:
- `ENSW:0xF800` → Full red frame (single letter word)
- `NSW:0xF800` → Left edge of word (North, South, West borders)  
- `NS:0xF800` → Middle of word (North, South only)
- `NSE:0xF800` → Right edge of word (North, South, East borders)
- `:` → Clear all borders

### Performance Impact:
- **75% reduction in border message volume** (4 messages → 1 message per cube)
- **Major improvement** for high-frequency word marking operations  
- **Verified working** with RGB565 color format (`0xF800` = red)

### Code Locations:
Named rather than numbered, because line numbers rot and these already had.
- ESP32: `handleConsolidatedBorderCommand()` in `src/main.cpp`
- Python: `_mark_tiles_for_guess()` in `src/hardware/cubes_to_game/`
- Topic: `cube/{id}/border`

## Sleep Mode: HUB75 Power-Off (v6 boards)

The v6 PCB has a TPS22975 load switch on GPIO5 that gates 5V to the HUB75 panel. Cutting power in deep sleep requires a specific sequence because:
1. I2S DMA continuously drives HUB75 data pins — must be stopped first
2. HUB75 data pins at 3.3V backfeed ~2.2V through the panel's clamping diodes — must be tri-stated
3. Non-RTC GPIO states don't persist through deep sleep — `gpio_deep_sleep_hold_en()` required

**Sleep sequence** (`enterSleepMode()`): `stopDMAoutput()` → tri-state all HUB75 pins → `gpio_hold_en(GPIO_NUM_5)` → `gpio_deep_sleep_hold_en()` → `esp_deep_sleep_start()`

**Wake sequence** (`setup()`): `gpio_deep_sleep_hold_dis()` → `gpio_hold_dis(GPIO_NUM_5)` → `pinMode(5, OUTPUT)` → `digitalWrite(5, HIGH)`

**PCB note**: The "EN" test pad is the ESP32 chip enable/reset — NOT the TPS22975 enable. GPIO5 (TPS22975 control) has no test pad.

## Testing Notes
- Native tests run utility functions without ESP32 dependencies
- All tests must pass before deployment
- A MAC the compiled table does not know is fatal by design, not tolerated:
  `getCubeIpOctet()` prints `FATAL: MAC not in cube table` and halts, because
  a board with no octet has no address to be reached at. The `amoled_brick`
  build is the exception: bricks take a DHCP address, are not in the table,
  and publish the address they got to retained `cube/device/{MAC}/ip`
- A sleeping cube checks in every `sleep_interval_s` seconds (default **20**,
  overridable via `cube/{id}/sleep_interval`), holding the radio up for
  `KEEPALIVE_CHECKIN_WINDOW_MS` each time. That dwell is also the current pulse
  that stops a USB-C power bank cutting off on low draw, so it is a power
  requirement, not just a timeout
- Whether it goes back to sleep is decided by the retained
  `cube/device/{MAC}/auto_sleep` flag, keyed by MAC so a board with no slot is
  reachable too. `tools/wake.sh` clears it; publishing to a slot-numbered topic
  does nothing at all, which is silent rather than an error
- Comments should only refer to the current state of the code. They should not describe any changes from previous states ("More detailed error handling" or "code move to ...")
- Any references to future state in the code should be in a TODO.
- Do not comment code that is obvious. (And if code isn't obvious, try to rewrite it so that it is obvious)
- Be wary of putting information in comments that repeats the same information in the code. There generally should only be one source of truth.
