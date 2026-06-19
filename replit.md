# Robot Clock — ESP32-S3 N16R8 (SenseCAP Watcher)

## Project overview
Robot Clock firmware for the SenseCAP Watcher (ESP32-S3 16MB flash / 8MB PSRAM).
Displays the time in three clock face styles on the 412×412 round LCD while playing
robot personality GIF animations stored on the SD card.

## Architecture

### State machine (`robot_state.c`)
| State | Description |
|---|---|
| `CLOCK` | Default — shows the active clock face, ticks every second |
| `ANIM` | Playing a random GIF from SD card, clock hidden |
| `YAWN` | Playing `yawn.gif` (sleep transition) |
| `ASLEEP` | Looping `sleepy.gif` at 20% brightness |
| `TIME_SET` | Setting time via the button |

### Timers
- **anim_timer** — fires after `MOCHI_ANIM_INTERVAL_SEC` (default 30 s) of clock idle → plays random GIF
- **sleep_timer** — fires after `MOCHI_SLEEP_INTERVAL_SEC` (default 180 s) of clock idle → yawn → sleep
- **deep_sleep_timer** — fires after `MOCHI_DEEP_SLEEP_TIMEOUT_SEC` (default 600 s) → deep sleep

### Button controls
| Action | State | Effect |
|---|---|---|
| Short press | CLOCK | Cycle clock face |
| Short press | TIME_SET | Increment current field (hours / minutes) |
| Short press | ASLEEP/ANIM | Wake / reset timers |
| Long press | CLOCK | Enter time-set mode (hours first) |
| Long press | TIME_SET (hours) | Advance to minutes |
| Long press | TIME_SET (minutes) | Confirm, return to CLOCK |

### Clock faces (button cycles through)
1. **Digital** — HH:MM large, :SS small, date below
2. **Arc Analog** — Three concentric arc rings (hour/minute/second) with time overlay
3. **Minimal** — HH:MM only in cyan, full-screen

### Animations
All GIF files on the SD card root are loaded. Special named GIFs:
- `yawn.gif` — played when robot gets sleepy
- `sleepy.gif` — looped while asleep
- `blank.gif` — idle/transition placeholder
- Everything else plays randomly during idle animation intervals

## SNTP / Time sync
On every boot the board connects to WiFi (if SSID is set), syncs Philippines Standard Time
(PHT UTC+8) from `pool.ntp.org`, then **disconnects WiFi** to save power.
The internal ESP32-S3 RTC keeps accurate time until next power-cycle.
Deep sleep retains RTC — time is NOT lost on sleep/wake.

Philippine timezone is hardcoded as POSIX `"PHT-8"` (UTC+8, applied unconditionally).

## Web Flasher
The `flasher/` directory contains a standalone HTML page using
[esp-web-tools](https://esphome.github.io/esp-web-tools/) to flash directly from Chrome/Edge
via Web Serial API — no esptool or drivers needed.

### Usage
```bash
idf.py build          # compile firmware
bash build_flasher.sh # copy binaries to flasher/firmware/
python -m http.server 8080 --directory flasher
# open http://localhost:8080 in Chrome/Edge
```

## Configuration (`menuconfig` → Mochi)
| Key | Default | Description |
|---|---|---|
| `MOCHI_ANIM_INTERVAL_SEC` | 30 | Seconds before random animation |
| `MOCHI_SLEEP_INTERVAL_SEC` | 180 | Seconds before yawn/sleep |
| `MOCHI_DEEP_SLEEP_TIMEOUT_SEC` | 600 | Seconds before deep sleep |

## Build
```
idf.py build flash monitor
```

## SD card contents
Copy the GIF files from the `animation/` folder to the root of the SD card.
```
/sdcard/blank.gif
/sdcard/yawn.gif
/sdcard/sleepy.gif
/sdcard/smile.gif
... (all other GIFs)
```

## User preferences
- Language: Filipino / Taglish OK for comments and responses
