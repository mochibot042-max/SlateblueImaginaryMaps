# Robot Clock — DOIT ESP32 DevKit V1

A robot personality clock for the **DOIT ESP32 DevKit V1** (classic ESP32) with:
- **I2C OLED 128×64** (SSD1306 or SH1106) — shows clock faces
- **microSD card** (SPI) — stores robot GIF animations
- **PCM5102 I2S DAC module** — plays robot pop sounds
- **Push button** — time-set and wake controls
- Auto-sync to **Philippines Standard Time (PHT UTC+8)** via SNTP

---

## Wiring

### I2C OLED → ESP32 DevKit V1

```
OLED Module          DOIT ESP32 DevKit V1
──────────────────   ─────────────────────
GND              →   GND
VCC              →   3.3V  (huwag gamitin ang 5V)
SCL              →   GPIO 22
SDA              →   GPIO 21
```

---

### SD Card (SPI) → ESP32 DevKit V1

Gumagana sa dalawang paraan:

#### Paraan A: SD Card Module/Breakout Board

```
SD Card Module       DOIT ESP32 DevKit V1
──────────────────   ─────────────────────
GND              →   GND
VCC              →   3.3V
SCK / CLK        →   GPIO 18
MOSI / DI        →   GPIO 23
MISO / DO        →   GPIO 19
CS               →   GPIO 5
```

#### Paraan B: MicroSD-to-SD Adapter (₱5 lang, i-solder!)

Ang gold contacts sa dulo ng microSD adapter (8 pins, kaliwa→kanan):

```
  ┌──────────────────────────────────────────┐
  │  [1]   [2]  [3]  [4]   [5]  [6]  [7]  [8] │
  │  NC    CS   DI  VCC   CLK  GND   DO   NC  │
  └──────────────────────────────────────────┘
          ↑    ↑    ↑     ↑    ↑    ↑
        GPIO GPIO 3.3V GPIO GND GPIO
          5   23        18       19
```

| Pin # | Label | Ikonekta sa |
|:-----:|-------|:-----------:|
| 1 | DAT2 | NC |
| **2** | **CS** | **GPIO 5** |
| **3** | **DI (MOSI)** | **GPIO 23** |
| **4** | **VDD** | **3.3V** |
| **5** | **CLK** | **GPIO 18** |
| **6** | **GND** | **GND** |
| **7** | **DO (MISO)** | **GPIO 19** |
| 8 | DAT1 | NC |

---

### PCM5102 I2S DAC → ESP32 DevKit V1

```
PCM5102 Module       DOIT ESP32 DevKit V1
──────────────────   ─────────────────────
GND              →   GND
VIN              →   3.3V
BCK              →   GPIO 26  (bit clock)
LCK / LRC        →   GPIO 25  (word select / LRCK)
DIN              →   GPIO 27  (data in)
FMT              →   GND      (I2S format, hindi left-justified)
XSMT             →   3.3V     (unmute — KAILANGAN ito!)
SCK              →   GND      (free-running internal oscillator)
```

> **XSMT** — ito ang soft-mute pin. Dapat **3.3V** ang koneksyon nito
> para marinig ang tunog. Kung GND, walang lalabas na audio.

---

### Button → ESP32 DevKit V1

Ginagamit ang **GPIO 0** — ito rin ang BOOT button ng DevKit V1,
pero safe gamitin bilang user button pagkatapos ng boot.

```
GPIO 0 ──────┬──── 3.3V (internal pull-up, hindi na kailangan ng external)
             │
           [BTN]   ← push button
             │
            GND
```

O kaya ay direkta lang i-connect ang button pins — kasama na ang
internal pull-up resistor sa code.

---

## SD Card Contents

Kopyahin ang GIF files sa **root ng SD card** (hindi sa folder):

```
/sdcard/blank.gif     ← placeholder / idle
/sdcard/yawn.gif      ← robot nag-iyawn (bago matulog)
/sdcard/sleepy.gif    ← looped habang natutulog
/sdcard/smile.gif     ← example random animation
... (lahat ng iba pang .gif files)
```

Optional: WAV files para sa custom sounds:
```
/sdcard/yawn.wav      ← halimbawa (16-bit PCM, kahit anong sample rate)
```

---

## Clock Faces (128×64 OLED)

| # | Face | Description |
|---|------|-------------|
| 1 | **Digital** | HH:MM malaki, :SS maliit, date sa ibaba |
| 2 | **Arc Analog** | Tatlong concentric arc rings (hour/min/sec) |
| 3 | **Minimal** | HH:MM lang, cyan, puno ng screen |

---

## Button Controls

| Action | State | Effect |
|--------|-------|--------|
| Short press | CLOCK | Cycle clock face |
| Short press | TIME_SET | Increment current field (hours / minutes) |
| Short press | ASLEEP / ANIM | Wake / reset timers |
| Long press | CLOCK | Enter time-set mode (hours) |
| Long press | TIME_SET (hours) | Advance to minutes |
| Long press | TIME_SET (minutes) | Confirm, return to CLOCK |

---

## Robot State Machine

| State | Description |
|-------|-------------|
| `CLOCK` | Default — nagtitick bawat segundo |
| `ANIM` | Nag-a-play ng random GIF mula SD card |
| `YAWN` | Nag-a-play ng `yawn.gif` (transition sa tulog) |
| `ASLEEP` | Loop `sleepy.gif`, 20% brightness |
| `TIME_SET` | Manual time setting mode |

---

## Timers

| Timer | Default | Description |
|-------|---------|-------------|
| `anim_timer` | 30s | Idle sa CLOCK → random animation |
| `sleep_timer` | 180s | Idle → yawn → matulog |
| `deep_sleep_timer` | 600s | Deep sleep (GPIO 0 wake) |

---

## Build at Flash

```bash
idf.py menuconfig    # i-configure ang WiFi SSID, GPIO pins, intervals
idf.py build
idf.py flash monitor
```

### GPIO Pins (menuconfig → Mochi → GPIO Pin Assignments)

Lahat ng pins ay configurable sa `menuconfig`. Defaults:

| Signal | GPIO | Notes |
|--------|------|-------|
| OLED SDA | 21 | I2C data |
| OLED SCL | 22 | I2C clock |
| SD CS | 5 | SPI chip select |
| SD MOSI | 23 | SPI data out |
| SD CLK | 18 | SPI clock |
| SD MISO | 19 | SPI data in |
| Button | 0 | BOOT button, active-low |
| PCM5102 BCK | 26 | I2S bit clock |
| PCM5102 LRC | 25 | I2S word select |
| PCM5102 DIN | 27 | I2S data |

---

## SNTP / Time Sync

Sa bawat boot, konokonekta sa WiFi (kung may SSID na naka-set),
nagsi-sync ng **PHT UTC+8** mula `pool.ntp.org`, tapos nagdi-disconnect.
Ang internal RTC ng ESP32 ang nagtatandaan ng oras hanggang sa susunod na power-cycle.

Kung walang WiFi → manual time-set gamit ang long-press ng button.

---

## Web Flasher

Ang `flasher/` directory ay may standalone HTML page para sa
OTA flashing gamit ang Chrome/Edge Web Serial API.

```bash
idf.py build
bash build_flasher.sh
# I-open http://localhost:5000 sa Chrome/Edge
```

---

## Configuration (menuconfig → Mochi)

| Key | Default | Description |
|-----|---------|-------------|
| `MOCHI_ANIM_INTERVAL_SEC` | 30 | Seconds bago mag-random animation |
| `MOCHI_SLEEP_INTERVAL_SEC` | 180 | Seconds bago mag-yawn/sleep |
| `MOCHI_DEEP_SLEEP_TIMEOUT_SEC` | 600 | Seconds bago mag-deep sleep |
| `MOCHI_LONG_PRESS_MS` | 800 | Long-press threshold sa ms |
| `MOCHI_WIFI_SSID` | (blank) | WiFi SSID para sa SNTP |
| `MOCHI_WIFI_PASS` | (blank) | WiFi password |
