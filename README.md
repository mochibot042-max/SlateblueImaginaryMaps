# 🤖 Robot Clock — SenseCAP Watcher

A robot personality clock for the **SenseCAP Watcher** (ESP32-S3 N16R8). Displays the time in three styles, plays robot GIF animations, auto-syncs to **Philippines Standard Time (PHT UTC+8)** via WiFi, and naps when idle.

---

## 📺 Clock Faces

| Digital | Arc Analog | Minimal |
|:-------:|:----------:|:-------:|
| HH:MM large, :SS, date | 3 concentric arc rings (hour/min/sec) | HH:MM only, full screen |

---

## 🤖 Robot Auto-Animation Flow

```
Boot
 └─▶ WiFi connect → SNTP sync (PHT) → WiFi OFF
 └─▶ Show clock face (updates every second)
       │
       ├─ After 30s idle ──▶ Random robot GIF ──▶ back to clock
       │
       ├─ After 3 min idle ─▶ yawn.gif ──▶ sleepy.gif loop (20% brightness)
       │
       └─ After 10 min idle ─▶ Deep sleep (button to wake)
```

---

## 🔌 Hardware

### What you need

| Item | Notes |
|------|-------|
| **SenseCAP Watcher W1-A** | ESP32-S3-N16R8, 412×412 round LCD, built-in knob button |
| **microSD card** | Any size, FAT32 formatted |
| **USB-C cable** | For power and flashing |
| **WiFi router** | For SNTP time sync (optional — button time-set works offline) |

---

## 🗺️ SenseCAP Watcher GPIO Map

> All peripherals are **built into the Watcher** — no external wiring needed for the base clock. The table below is for reference if you want to extend the project (e.g. add external sensors via the Grove port).

### Main SPI Bus (SPI2) — SD Card

| Signal | ESP32-S3 GPIO |
|--------|--------------|
| SCLK   | GPIO **4**   |
| MOSI   | GPIO **5**   |
| MISO   | GPIO **6**   |
| SD CS  | GPIO **46**  |

### Quad-SPI Bus (SPI3) — LCD Display

| Signal  | ESP32-S3 GPIO |
|---------|--------------|
| PCLK    | GPIO **7**   |
| DATA0   | GPIO **9**   |
| DATA1   | GPIO **1**   |
| DATA2   | GPIO **14**  |
| DATA3   | GPIO **13**  |
| LCD CS  | GPIO **45**  |
| LCD DC  | GPIO **1**   |
| Backlight | GPIO **8** |

### I2C Bus 0 (General) — IO Expander PCA9535

| Signal       | ESP32-S3 GPIO |
|--------------|--------------|
| SDA          | GPIO **47**  |
| SCL          | GPIO **48**  |
| INT          | GPIO **2**   |

> The IO Expander drives power rails (LCD, SD, codec) and the knob button.

### I2C Bus 1 — Touch Controller (SPD2010)

| Signal | ESP32-S3 GPIO |
|--------|--------------|
| SDA    | GPIO **39**  |
| SCL    | GPIO **38**  |

### Knob / Button

| Signal     | Pin |
|------------|-----|
| Encoder A  | GPIO **41** |
| Encoder B  | GPIO **42** |
| Button     | IO Expander **Pin 3** (via PCA9535 I2C) |

### Audio I2S — Speaker Codec

| Signal | ESP32-S3 GPIO |
|--------|--------------|
| MCLK   | GPIO **10**  |
| SCLK   | GPIO **11**  |
| LRCK   | GPIO **12**  |
| DIN    | GPIO **15**  |
| DOUT   | GPIO **16**  |

### Miscellaneous

| Signal            | GPIO / Note               |
|-------------------|--------------------------|
| Battery ADC       | GPIO **3** (ADC CH2)     |
| RGB LED           | GPIO **40**              |
| AI Chip UART TX   | GPIO **17**              |
| AI Chip UART RX   | GPIO **18**              |
| AI Chip SPI CS    | GPIO **21**              |

### Grove Connector (External Expansion)

The Watcher has a **Grove port** on the side that exposes the General I2C bus (GPIO 47/48). You can connect any Grove I2C sensor directly — no soldering required.

```
Grove Connector pinout:
  Pin 1 – SDA  (GPIO 47)
  Pin 2 – SCL  (GPIO 48)
  Pin 3 – 3.3V
  Pin 4 – GND
```

---

## 🔧 Button Controls

| Action | What happens |
|--------|-------------|
| **Short press** (clock showing) | Cycle clock face: Digital → Arc → Minimal |
| **Short press** (time-set mode) | Increment current field (hour or minute) |
| **Short press** (asleep / animation) | Wake up, reset idle timers |
| **Long press** (clock showing) | Enter **time-set mode** — hours blink |
| **Long press** (time-set, hours) | Advance to minutes |
| **Long press** (time-set, minutes) | Confirm and return to clock |

---

## 📡 WiFi Time Sync (Philippines)

The robot automatically syncs the correct PH time on every boot:

1. Connects to your WiFi using the credentials you set in menuconfig
2. Syncs with `pool.ntp.org` → sets **PHT (UTC+8)**
3. **Disconnects WiFi** immediately — clock runs on internal RTC
4. Deep sleep keeps the RTC running — time is never lost between sleeps
5. Power cut → resyncs on next boot automatically

If WiFi is not configured or unavailable: clock still works, timezone is PHT, use the button to set time manually.

---

## 📁 SD Card Setup

1. Format microSD as **FAT32**
2. Copy **all** `.gif` files from the `animation/` folder to the **root** of the SD card
3. Make sure these are present (used by the sleep system):

```
/blank.gif    ← idle placeholder
/yawn.gif     ← sleepy transition animation
/sleepy.gif   ← looped sleep animation
```

4. All other GIFs play randomly during the idle animation interval

---

## ⚡ Web Flasher (No esptool needed)

Flash directly from Chrome/Edge using the Web Flasher — no driver installation needed.

> The web flasher runs as the preview app in this project. Open the preview tab to use it.

### Steps

```bash
# 1. Set WiFi credentials
idf.py menuconfig
# → Component config → Mochi → WiFi SSID / WiFi Password

# 2. Build firmware
idf.py build

# 3. Copy binaries to flasher/
bash build_flasher.sh

# 4. Connect board via USB-C, open the preview, click "Connect & Flash"
```

### Manual binary locations (after `idf.py build`)

| File | Source | Flash offset |
|------|--------|-------------|
| `bootloader.bin` | `build/bootloader/bootloader.bin` | `0x0000` |
| `partition-table.bin` | `build/partition_table/partition-table.bin` | `0x8000` |
| `robot_clock.bin` | `build/minimal.bin` | `0x10000` |

---

## ⚙️ Configuration

Run `idf.py menuconfig` → **Component config → Mochi**:

| Setting | Default | Description |
|---------|---------|-------------|
| `MOCHI_WIFI_SSID` | *(blank)* | Your WiFi network name |
| `MOCHI_WIFI_PASS` | *(blank)* | Your WiFi password |
| `MOCHI_ANIM_INTERVAL_SEC` | 30 | Seconds idle before random robot animation |
| `MOCHI_SLEEP_INTERVAL_SEC` | 180 | Seconds idle before yawn/sleep |
| `MOCHI_DEEP_SLEEP_TIMEOUT_SEC` | 600 | Seconds before deep sleep |

---

## 🛠️ Build from Source

**Requirements:** ESP-IDF v5.4+

```bash
# Clone and set up
git clone <this-repo>
idf.py menuconfig   # Set WiFi SSID/password under Mochi settings
idf.py build
idf.py flash monitor
```

Press `Ctrl+]` to exit the serial monitor.

---

## 🗂️ Project Structure

```
├── main/
│   ├── main.c          Entry point
│   ├── board.c/.h      Hardware init (display, button, deep sleep)
│   ├── screen.c/.h     Display manager (clock / GIF modes)
│   ├── robot_state.c/.h  State machine (clock → anim → yawn → sleep)
│   ├── clock_face.c/.h   LVGL clock faces (Digital, Arc, Minimal)
│   ├── time_mgr.c/.h     RTC wrapper + PHT timezone
│   ├── sntp_mgr.c/.h     WiFi + SNTP sync (background task)
│   └── gif_loader.c/.h   SD card GIF loader (random + named)
├── animation/          GIF source files (copy to SD card root)
├── flasher/
│   ├── index.html      Web flasher site
│   ├── manifest.json   Firmware manifest for esp-web-tools
│   └── firmware/       Place compiled binaries here
├── build_flasher.sh    Script to copy build outputs to flasher/
└── partitions.csv      Custom partition table (3MB app)
```

---

## 📄 License

Firmware source: [Apache License 2.0](LICENSE)

GIF animations in `animation/`: property of [Dasai](https://dasai.co) — included for personal use with this project.
