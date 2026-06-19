# 🤖 Robot Clock — ESP32-S3 N16R8 + I2C OLED

A robot personality clock for a generic **ESP32-S3 N16R8** dev board with an external **I2C OLED display** (0.91" or 1.3" — SSD1306/SH1106). Displays time in multiple formats, plays robot GIF animations from SD card, auto-syncs to **Philippines Standard Time (PHT UTC+8)**, and sleeps when idle.

---

## 🔌 WIRING

### Parts needed

| Part | Description |
|------|-------------|
| ESP32-S3 N16R8 | Any dev board with the N16R8 chip |
| I2C OLED | 0.91" or 1.3" — 4-pin I2C (SSD1306 or SH1106) |
| microSD card module | SPI-based SD card breakout board |
| Push button × 1 | Momentary tactile button (time-set / wake) |
| Resistor 10kΩ × 1 | Pull-up for button (or use internal pull-up) |
| USB-C cable | For power and flashing |

---

### 🖥️ I2C OLED → ESP32-S3

```
OLED Module (4 pins)          ESP32-S3 N16R8
┌─────────────────┐           ┌─────────────────┐
│                 │           │                 │
│  GND ───────────┼───────────┼─── GND          │
│  VCC ───────────┼───────────┼─── 3.3V         │
│  SCL ───────────┼───────────┼─── GPIO 9       │
│  SDA ───────────┼───────────┼─── GPIO 8       │
│                 │           │                 │
└─────────────────┘           └─────────────────┘
```

> ⚠️ Gamitin ang **3.3V lang** — hindi 5V. Karamihan ng I2C OLED ay 3.3V–5V tolerant pero mas safe ang 3.3V para sa ESP32.

---

### 🃏 SD Card → ESP32-S3 (SPI)

#### Option A: SD card breakout module (madaling gamitin)
```
SD Card Module (SPI)          ESP32-S3 N16R8
┌─────────────────┐           ┌─────────────────┐
│  GND ───────────┼───────────┼─── GND          │
│  VCC ───────────┼───────────┼─── 3.3V         │
│  SCK ───────────┼───────────┼─── GPIO 12      │
│  MOSI ──────────┼───────────┼─── GPIO 11      │
│  MISO ──────────┼───────────┼─── GPIO 13      │
│  CS  ───────────┼───────────┼─── GPIO 10      │
└─────────────────┘           └─────────────────┘
```

#### Option B: MicroSD-to-SD adapter lang (₱5 sa tindahan, direct solder!)

Yung plastic adapter na ginagamit pag nag-iinsert ng microSD sa laptop — yun gagamitin. I-solder lang ang wires sa gold contacts sa dulo ng adapter.

```
microSD Adapter — tingnan ang gold contacts (8 pins, left to right):

  ┌──────────────────────────────────────┐
  │  [1]  [2]  [3]  [4]  [5]  [6]  [7]  [8] │
  │   NC   CS   DI  VCC  CLK  GND   DO   NC │
  └──────────────────────────────────────┘
        ↑    ↑    ↑    ↑    ↑    ↑
      skip GPIO GPIO 3.3V GPIO GND GPIO   skip
             10   11       12       13
```

| Adapter Pin | Label | ESP32-S3 GPIO |
|:-----------:|-------|:-------------:|
| 1 | DAT2 | NC (hindi gamitin) |
| **2** | **CS** | **GPIO 10** |
| **3** | **DI (MOSI)** | **GPIO 11** |
| **4** | **VDD** | **3.3V** |
| **5** | **CLK** | **GPIO 12** |
| **6** | **GND** | **GND** |
| **7** | **DO (MISO)** | **GPIO 13** |
| 8 | DAT1 | NC (hindi gamitin) |

> ⚠️ **Tips para sa SD adapter approach:**
> - Gamitin ang soldering iron nang maingat — maingat sa contacts, manipis lang siya
> - Maglagay ng **10kΩ pull-up resistor** sa pagitan ng MISO (pin 7) at 3.3V para mas stable
> - Siguraduhing ang microSD card naka-lock sa loob ng adapter bago i-solder
> - I-tape o i-hot glue ang adapter para hindi gumalaw ang wires

---

### 🔘 Button → ESP32-S3

```
                    10kΩ
GPIO 0 ──────┬────[=====]──── 3.3V
             │
           [BTN]    ← push button
             │
            GND
```

**Short press** = cycle clock face / increment time field  
**Long press** = enter/advance/exit time-set mode

> ✅ Alternatively: enable internal pull-up in code and wire button directly GPIO → GND (no resistor needed).

---

### 📊 Complete pin table

| Signal | ESP32-S3 GPIO | Connected to |
|--------|:-------------:|--------------|
| OLED SDA | **GPIO 8** | OLED SDA |
| OLED SCL | **GPIO 9** | OLED SCL |
| SD MOSI | **GPIO 11** | SD card MOSI |
| SD CLK | **GPIO 12** | SD card SCK |
| SD MISO | **GPIO 13** | SD card MISO |
| SD CS | **GPIO 10** | SD card CS |
| Button | **GPIO 0** | One leg → GPIO 0, other leg → GND |
| VCC (OLED + SD) | **3.3V** | 3.3V rail |
| GND | **GND** | GND rail |

---

### 🗺️ Full wiring diagram

```
                    ESP32-S3 N16R8
                 ┌──────────────────┐
           3.3V ─┤ 3V3          GND ├─ GND
                 │                  │
    OLED SDA ────┤ GPIO 8           │
    OLED SCL ────┤ GPIO 9           │
                 │                  │
    SD MOSI  ────┤ GPIO 11          │
    SD CLK   ────┤ GPIO 12          │
    SD MISO  ────┤ GPIO 13          │
    SD CS    ────┤ GPIO 10          │
                 │                  │
    BUTTON   ────┤ GPIO 0       GND ├─── BUTTON (other leg)
                 │                  │
                 └──────────────────┘


 I2C OLED                    SD Card Module
┌──────────┐                ┌──────────────┐
│ GND ─────┼── GND          │ GND ─────────┼── GND
│ VCC ─────┼── 3.3V         │ VCC ─────────┼── 3.3V
│ SCL ─────┼── GPIO 9       │ SCK ─────────┼── GPIO 12
│ SDA ─────┼── GPIO 8       │ MOSI ────────┼── GPIO 11
└──────────┘                │ MISO ────────┼── GPIO 13
                            │ CS ──────────┼── GPIO 10
                            └──────────────┘
```

---

## 📺 Clock Faces (cycle with button)

| Mode | Display |
|------|---------|
| **Digital** | `HH:MM` malaki, `:SS` maliit, petsa sa ibaba |
| **Arc Analog** | 3 concentric rings (hour/min/sec) |
| **Minimal** | `HH:MM` lang, full screen |

---

## 🤖 Auto-animation flow

```
Boot
 └─▶ WiFi connect → SNTP sync (PHT UTC+8) → WiFi OFF
 └─▶ Show clock face (updates every second)
       │
       ├─ After 30s idle ──▶ Random robot GIF ──▶ balik clock
       │
       ├─ After 3 min idle ─▶ yawn.gif ──▶ sleepy.gif loop (dim 20%)
       │
       └─ After 10 min idle ─▶ Deep sleep (press button to wake)
```

---

## 🔘 Button controls

| Aksiyon | State | Nangyayari |
|---------|-------|-----------|
| **Short press** | Clock | Mag-cycle ng clock face |
| **Short press** | Time-set | +1 sa current field (hour o minute) |
| **Short press** | Sleeping | Gising! Balik clock |
| **Long press** | Clock | Pumasok sa **time-set** (hours muna, nagbi-blink) |
| **Long press** | Time-set (hours) | Pindot ulit → pindahin sa minutes |
| **Long press** | Time-set (minutes) | Confirm → balik clock |

---

## 📡 WiFi Time Sync (Philippines)

Sa bawat boot:
1. Mag-co-connect sa WiFi (SSID/password na ni-set sa menuconfig)
2. Mag-se-sync sa `pool.ntp.org` → **PHT (UTC+8)**
3. Mag-di-disconnect ng WiFi — tumatakbo na sa internal RTC
4. Deep sleep → hindi nawawala ang oras (RTC continues)
5. Power cut → mag-re-resync sa next boot

Kung walang WiFi → ok lang, PHT timezone pa rin, manual time-set via button.

---

## 📁 SD Card Setup

1. Format microSD bilang **FAT32**
2. I-copy ang lahat ng `.gif` files mula sa `animation/` folder papunta sa **root** ng SD card
3. Siguraduhin na nandoon ang:

```
/blank.gif    ← idle placeholder
/yawn.gif     ← sleepy transition
/sleepy.gif   ← sleep loop animation
```

4. Lahat ng iba pang GIF → random na magpi-play sa idle

---

## ⚡ Web Flasher

Flash directly from Chrome/Edge — no drivers, no esptool.

> Ang web flasher ay naka-run bilang preview ng project na ito. Buksan ang preview tab.

```bash
# 1. Set WiFi credentials
idf.py menuconfig
# → Component config → Mochi → WiFi SSID / WiFi Password

# 2. Build
idf.py build

# 3. Copy binaries
bash build_flasher.sh

# 4. Preview tab → Connect & Flash
```

### Manual binary locations (after `idf.py build`)

| File | Source | Flash offset |
|------|--------|-------------|
| `bootloader.bin` | `build/bootloader/bootloader.bin` | `0x0000` |
| `partition-table.bin` | `build/partition_table/partition-table.bin` | `0x8000` |
| `robot_clock.bin` | `build/minimal.bin` | `0x10000` |

---

## ⚙️ Configuration

`idf.py menuconfig` → **Component config → Mochi**:

| Setting | Default | Description |
|---------|---------|-------------|
| `MOCHI_WIFI_SSID` | *(blank)* | WiFi SSID mo |
| `MOCHI_WIFI_PASS` | *(blank)* | WiFi password |
| `MOCHI_ANIM_INTERVAL_SEC` | 30 | Seconds bago mag-random animation |
| `MOCHI_SLEEP_INTERVAL_SEC` | 180 | Seconds bago mag-yawn/sleep |
| `MOCHI_DEEP_SLEEP_TIMEOUT_SEC` | 600 | Seconds bago mag-deep sleep |

---

## 🛠️ Build

**Requirement:** ESP-IDF v5.4+

```bash
idf.py menuconfig   # set WiFi creds
idf.py build
idf.py flash monitor
```

`Ctrl+]` para lumabas sa monitor.

---

## 🗂️ Project Structure

```
├── main/
│   ├── main.c            Entry point
│   ├── board.c/.h        Hardware init
│   ├── screen.c/.h       Display manager (clock / GIF)
│   ├── robot_state.c/.h  State machine
│   ├── clock_face.c/.h   LVGL clock faces
│   ├── time_mgr.c/.h     RTC + PHT timezone
│   ├── sntp_mgr.c/.h     WiFi + SNTP sync
│   └── gif_loader.c/.h   SD card GIF loader
├── animation/            GIF files (copy to SD card root)
├── flasher/              Web flasher site
└── build_flasher.sh      Copy build outputs to flasher/
```

---

## 📄 License

Firmware: [Apache License 2.0](LICENSE)  
GIF animations: property of [Dasai](https://dasai.co) — for personal use only.
