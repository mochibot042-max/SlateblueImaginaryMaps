---
name: Robot Clock ESP32
description: Key decisions for the SenseCAP Watcher robot clock firmware project
---

# Robot Clock — ESP32-S3 N16R8 SenseCAP Watcher

## Hardware
- ESP32-S3, 16MB flash (N16), 8MB PSRAM (R8)
- Round 412×412 LCD (not traditional OLED — user calls it OLED generically)
- SD card for GIFs, button = encoder knob via IO expander PCA9535

## Locking
- `esp_lvgl_port` uses `xSemaphoreCreateRecursiveMutex()` — calling `lvgl_port_lock(0)` from within LVGL callbacks (e.g. gif_done_cb) is safe, no deadlock.
- `lv_timer_create` callbacks run inside the LVGL task, already hold the lock — no extra lock needed inside those.

## Architecture decisions
- `robot_state.c` is the central state machine; `screen.c` is pure display driver.
- Circular link dependency (screen.c calls robot_state.*, robot_state.c calls screen.*) is fine in C — no header cycle.
- Named GIF loading: `gif_loader_request_named(name, cb)` — searches by base filename without extension.
- Time is kept with ESP32 internal RTC via `settimeofday`/`gettimeofday`; defaults to 2025-01-01 if RTC not set.
- Button UX: short press = cycle face / increment timeset field; long press = enter/advance/exit timeset.

**Why:** Clean separation of concerns without a heavy RTOS event bus.

## Fonts
- `CONFIG_LV_FONT_MONTSERRAT_48=y` and `CONFIG_LV_FONT_MONTSERRAT_36=y` must be in sdkconfig.defaults for clock face labels.
- Without these, compilation fails at `&lv_font_montserrat_48` reference.
