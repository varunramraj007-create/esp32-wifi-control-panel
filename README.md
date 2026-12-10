# ESP32 Wi-Fi Control Panel — with over-the-air updates and automatic rollback

![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)
![ESP32](https://img.shields.io/badge/board-ESP32%20DevKit%20V1-E7352C)
![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.4-blue)
![Tests](https://img.shields.io/badge/host%20tests-143%20checks-brightgreen)
<!-- After pushing to GitHub, add the CI badge (replace OWNER/REPO):
[![CI](https://github.com/OWNER/REPO/actions/workflows/ci.yml/badge.svg)](https://github.com/OWNER/REPO/actions/workflows/ci.yml) -->

**sub1: level 1 of an ESP-IDF learning series.** It needs nothing but an ESP32
DevKit and a USB cable.

The ESP32 joins your home Wi-Fi and serves its own web page at
**`http://esp32-panel.local`**. From any phone or laptop on the same network you can:

- see live status: firmware version, running slot, uptime, Wi-Fi signal, free memory, last reset reason
- control the on-board LED: **off / on / blink / breathe** with a brightness slider
- rename the device (which also renames its `.local` address)
- **install new firmware over Wi-Fi.** If the new firmware is broken, the board
  **rolls back to the previous one by itself**

On first boot it doesn't know your Wi-Fi, so it opens a setup hotspot
(`ESP32-Setup-XXXX`) with a page for choosing your network, like a smart plug.

> **Status:** builds without warnings on ESP-IDF 5.4.4, and all 143 host test
> checks pass. **It hasn't run on a real board yet**, so
> [Build, flash and run](#7-build-flash-and-run) is the first hardware run.

---

## Contents

1. [Features](#1-features)
2. [Context: why this project?](#2-context-why-this-project)
3. [Hardware and connections](#3-hardware-and-connections)
4. [What to flash](#4-what-to-flash)
5. [How it works](#5-how-it-works)
6. [Project layout](#6-project-layout)
7. [Build, flash and run](#7-build-flash-and-run)
8. [JSON API](#8-json-api)
9. [Things worth noticing in the code](#9-things-worth-noticing-in-the-code)
10. [Tests and CI](#10-tests-and-ci)
11. [Limits](#11-limits)
12. [Troubleshooting](#12-troubleshooting)
13. [Experiments](#13-experiments)
14. [Contributing and license](#14-contributing-and-license)

---

## 1. Features

| Feature | Details |
|---|---|
| Wi-Fi setup hotspot | `ESP32-Setup-XXXX` + page at `192.168.4.1` that scans and lists nearby networks |
| Station mode | joins the saved network; falls back to setup mode if it can't connect within 15 s |
| Web control panel | single page, works on phone and desktop, light/dark theme, refreshes every 2 s |
| LED control | LEDC PWM (5 kHz, 13-bit) with gamma correction; 4 modes |
| Persistent settings | Wi-Fi, device name and LED mode/brightness kept in NVS |
| Friendly address | mDNS: `http://<name>.local` |
| OTA updates | streamed upload into the inactive slot, image verified before switching |
| Automatic rollback | new firmware runs on trial and must pass a 30 s self-test, or the bootloader goes back |
| BOOT button | short press toggles the LED; hold 5 s to forget Wi-Fi |
| CSRF protection | every POST needs an `X-Panel: 1` header |

---

## 2. Context: why this project?

Nearly every Wi-Fi product (smart plugs, bulbs, cameras, air purifiers) does
the same five things. sub1 builds each one with the ESP-IDF component that
real products use:

| What the product does | What you build | ESP-IDF part |
|---|---|---|
| First-time setup from your phone | setup hotspot + setup page | `esp_wifi` (AP+STA), `esp_netif` |
| Remembers settings after power loss | Wi-Fi, name and LED settings in flash | **NVS** (`nvs_flash`) |
| Has a friendly address | `http://<name>.local` | **mDNS** (`espressif/mdns`) |
| Is controlled from a page or app | web page + JSON API | **`esp_http_server`** |
| Updates itself safely | upload over Wi-Fi, trial boot, rollback | **`app_update` / `esp_ota_ops`**, partitions, bootloader rollback |

Later levels (BLE, MQTT/TLS, displays, audio, ESP-NOW, secure boot) build on
this base.

If you have built a custom bootloader before (A/B slots, trial boot,
rollback), you'll recognise the ideas. Here ESP-IDF's bootloader provides them:

| Concept | In sub1 |
|---|---|
| Slot A / slot B | `ota_0` / `ota_1` partitions |
| Boot state record | `otadata` partition |
| "Pending" trial boot | `ESP_OTA_IMG_PENDING_VERIFY` |
| App confirms itself | `esp_ota_mark_app_valid_cancel_rollback()` after the self-test |
| Rollback | not confirmed, crashed or reset during the trial, so the previous slot boots |

---

## 3. Hardware and connections

### 3.1 Parts

| # | Part | Qty | Approx. cost | Notes |
|---|---|---|---|---|
| 1 | ESP32 DevKit V1 (ESP-WROOM-32, **4 MB flash**) | 1 | ₹350–450 / $5–8 | uses the on-board LED (GPIO2) and BOOT button (GPIO0) |
| 2 | Micro-USB **data** cable | 1 | – | charge-only cables show no COM port |
| 3 | *Optional:* LED + 220 Ω resistor | 1 | ₹2 | only if your board has no LED on GPIO2 |
| 4 | *Optional:* 6×6 mm push button | 1 | ₹2–5 | only if you want an external button |
| – | A **2.4 GHz** Wi-Fi network | – | – | the ESP32 can't join 5 GHz networks |

### 3.2 Connections

**On a standard DevKit V1 there's nothing to wire. Plug in USB and go.**
These are the connections the firmware uses (pins are defined in
[`main/app_config.h`](main/app_config.h)):

| # | ESP32 pin | Connected to | On the board? | Direction | Used for |
|---|---|---|---|---|---|
| 1 | **Micro-USB** | your PC | yes | – | 5 V power, flashing, serial monitor (via the CP210x/CH340 USB-serial chip) |
| 2 | **GPIO1 (TX0) / GPIO3 (RX0)** | USB-serial chip | yes (internal) | out / in | log output at 115200 baud, flashing |
| 3 | **GPIO2** | blue LED → GND (active high) | yes, on most DevKit V1 | output | LEDC PWM channel 0, timer 0, 5 kHz, 13-bit |
| 4 | **GPIO0** | BOOT button → GND | yes | input, internal pull-up | short press = LED toggle; hold 5 s = forget Wi-Fi |
| 5 | **EN** | EN/RST button | yes | – | resets the chip |
| 6 | antenna | PCB antenna | yes | – | Wi-Fi 2.4 GHz |

```
                 ESP32 DevKit V1 (top view, USB at the bottom)
            ┌───────────────────────────────────────┐
            │            [ PCB antenna ]            │
            │                                       │
            │   EN  ●                     ● GPIO23  │
            │       ...                       ...   │
            │                     GPIO2 ● ──► blue LED (on board)
            │                     GPIO0 ● ──► BOOT button (on board)
            │       ...                       ...   │
            │   [EN]                         [BOOT] │
            │               [ micro-USB ]           │
            └───────────────────────────────────────┘
                              │
                          USB cable ──► PC (power + flash + monitor)
```

Pin positions differ between DevKit clones, so read the labels printed on your board.

### 3.3 Optional external parts

**External LED** (for boards without a GPIO2 LED):

| From | Through | To |
|---|---|---|
| GPIO2 | 220 Ω resistor | LED anode (long leg) |
| LED cathode (short leg, flat side) | – | GND |

```
ESP32 GPIO2 ──── 220 Ω ────►|──── GND
                          LED
```

**External button** (in parallel with BOOT; no resistor, the internal pull-up is on):

| From | Through | To |
|---|---|---|
| GPIO0 | push button | GND |

> ⚠ **GPIO0 and GPIO2 are strapping pins.** If GPIO0 is held low at power-up
> or reset, the chip enters download mode instead of running. Don't hold the
> button while pressing EN unless you want that. Never pull GPIO2 up to 3.3 V
> externally; an LED to GND, as shown, is fine.

---

## 4. What to flash

### 4.1 First time: over USB (four files)

`idf.py flash` writes all four. These are the addresses, if you flash by hand
or from CI artifacts:

| # | File (in `build/`) | Flash address | Size (approx.) | What it is |
|---|---|---|---|---|
| 1 | `bootloader/bootloader.bin` | **`0x1000`** | 26 KB | ESP-IDF second-stage bootloader, **rollback enabled** |
| 2 | `partition_table/partition-table.bin` | **`0x8000`** | 3 KB | the table from [`partitions.csv`](partitions.csv) |
| 3 | `ota_data_initial.bin` | **`0xF000`** | 8 KB | blank `otadata`: "boot `ota_0`" |
| 4 | `wifi_panel.bin` | **`0x20000`** | 860 KB | the application, into `ota_0` |

Flash settings: `--flash_mode dio --flash_freq 40m --flash_size 4MB` (also in `build/flash_args`).

### 4.2 Every update after that: over Wi-Fi (one file)

| Purpose | File | Where it lands | How |
|---|---|---|---|
| normal update | `build/wifi_panel.bin` | the OTA slot **not** running (`ota_0` ⇄ `ota_1`) | web page → *Firmware update* → *Upload & install* |
| rollback demo | `build-broken/wifi_panel.bin` | the other slot, then **rolled back** | same |

Never upload `bootloader.bin` or `partition-table.bin` through the web page.
The firmware refuses anything that isn't an app image.

### 4.3 Flash map (4 MB)

```
Address    Name        Size     Contents
0x001000   bootloader           ESP-IDF bootloader (rollback enabled)
0x008000   (table)              partition table
0x009000   nvs         24 KB    settings: ssid, pass, name, bright, mode  (namespace "panel")
0x00F000   otadata      8 KB    which slot boots next + trial state
0x011000   phy_init     4 KB    radio calibration data
0x020000   ota_0      1.9 MB    app slot A   ← USB flash writes here
0x200000   ota_1      1.9 MB    app slot B   ← first OTA update lands here
0x3E0000   (free)     128 KB
```

The app is about 860 KB, so each slot is 55% free.

---

## 5. How it works

```
             ┌──────────────────────── ESP32 ─────────────────────────┐
 Phone /     │                                                        │
 laptop  ──► │  web_server.c ── GET /  ─► index.html / setup.html     │
 browser     │      │           /api/status, /api/led, /api/name ...  │
             │      │           POST /api/ota ─► ota_update.c ──► flash (other slot)
             │      ▼                                                 │
             │  settings.c (NVS)   led_control.c (PWM on GPIO2)       │
             │  wifi_manager.c     button.c (BOOT button, GPIO0)      │
             │  mdns_service.c     panel_core/ (pure C, unit-tested)  │
             └────────────────────────────────────────────────────────┘
```

### Boot sequence ([`main/main.c`](main/main.c))

```
power on
  ├─ load settings from NVS (Wi-Fi, name, LED)
  ├─ start the LED with the saved mode
  ├─ Wi-Fi saved?  ── yes ─► join it (15 s) ── ok ─► STATION mode ─► mDNS name.local
  │                 │                          └ fail ┐
  │                 └─ no ────────────────────────────┴─► SETUP mode: hotspot ESP32-Setup-XXXX,
  │                                                       LED blinks, page at 192.168.4.1
  ├─ start the web server and the BOOT button
  └─ did this firmware just arrive by OTA?  ─► self-test (30 s): Wi-Fi ok + web server ok?
                                                 yes ─► confirm      no ─► roll back + restart
```

### An over-the-air update

```
1. You pick build/wifi_panel.bin in the page and click "Upload & install"
2. The browser POSTs the file to /api/ota (progress bar)
3. The ESP32 writes it, 4 KB at a time, into the slot that is NOT running
4. esp_ota_end() verifies the image (header + SHA-256); esp_ota_set_boot_partition() selects it
5. Restart → the bootloader starts the new firmware in "pending-verify" (trial) state
6. Self-test passes → confirmed ✔     Fails / crashes / resets → the bootloader goes back ✘
7. The page watches /api/status and tells you which happened
```

---

## 6. Project layout

```
.
├── README.md               you are here
├── LICENSE                 MIT
├── CONTRIBUTING.md
├── .github/
│   ├── workflows/ci.yml    host tests + ESP-IDF builds on every push
│   ├── ISSUE_TEMPLATE/     bug report, feature idea
│   └── PULL_REQUEST_TEMPLATE.md
├── CMakeLists.txt          ESP-IDF project file (name: wifi_panel)
├── version.txt             firmware version: bump it before every OTA update
├── partitions.csv          nvs + otadata + phy_init + ota_0 + ota_1
├── sdkconfig.defaults      4 MB flash, custom partitions, rollback on
├── sdkconfig.broken        extra setting for the rollback-demo build
├── dependencies.lock       pinned component versions (mdns)
├── main/
│   ├── main.c              boot sequence
│   ├── app_config.h        every pin / name / timing in one place
│   ├── wifi_manager.c/.h   station mode, setup hotspot, scanning
│   ├── settings.c/.h       NVS storage (validated on load and save)
│   ├── led_control.c/.h    LEDC PWM + a 20 ms LED task
│   ├── button.c/.h         BOOT button: short = LED toggle, 5 s = forget Wi-Fi
│   ├── mdns_service.c/.h   http://<name>.local
│   ├── web_server.c/.h     HTTP routes + JSON API
│   ├── ota_update.c/.h     upload handler + trial-boot self-test
│   ├── system_util.c/.h    delayed restart, reset reason, uptime
│   ├── Kconfig.projbuild   "Simulate a broken firmware" option
│   ├── idf_component.yml   pulls espressif/mdns from the Component Registry
│   └── www/                index.html, setup.html (baked into the firmware)
├── components/panel_core/  pure C logic, NO ESP-IDF calls
│   ├── form.c              read HTML form fields (url-decoding)
│   ├── json_util.c         escape text for JSON
│   ├── validate.c          SSID / password / name / percent rules
│   ├── button_fsm.c        debounce + short/long press detection
│   └── led_curve.c         off/on/blink/breathe maths, gamma
└── tests/                  host unit tests for panel_core (Makefile + 5 test files)
```

`panel_core` is kept free of ESP-IDF calls so it can be unit-tested on a PC
in milliseconds, with no board attached.

---

## 7. Build, flash and run

### 7.1 Tools

| Need | Install |
|---|---|
| **ESP-IDF v5.4** | Windows: [ESP-IDF Tools Installer](https://dl.espressif.com/dl/esp-idf/), then use its "ESP-IDF 5.4 PowerShell" shortcut. Linux/macOS: `install.sh` + `. export.sh` |
| USB-serial driver | CP210x or CH340, matching the chip next to the USB port |
| gcc + make (host tests only) | Ubuntu/WSL: `sudo apt install -y build-essential` |

### 7.2 Run the unit tests (no board)

```bash
make -C tests
```

Expected output ends with `ALL HOST TESTS PASSED` (143 checks).

### 7.3 Build

From an ESP-IDF shell, in this folder:

```powershell
idf.py build
```

The first build downloads the mDNS component (internet needed). It ends with
`Project build complete` and `wifi_panel.bin binary size 0xd6780 bytes … (55%) free`.

### 7.4 Flash over USB (once)

Find the port in Device Manager → *Ports (COM & LPT)* on Windows (e.g. `COM5`),
or `/dev/ttyUSB0` on Linux. Then:

```powershell
idf.py -p COM5 flash monitor
```

Or flash the four files yourself with esptool, run from `build/`:

```powershell
python -m esptool --chip esp32 -p COM5 -b 460800 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_freq 40m --flash_size 4MB 0x1000 bootloader/bootloader.bin 0x8000 partition_table/partition-table.bin 0xf000 ota_data_initial.bin 0x20000 wifi_panel.bin
```

If you see `Failed to connect`: hold **BOOT**, tap **EN**, release BOOT.
Quit the monitor with **Ctrl + ]**.

Expected log:

```
I (...) main:  sub1 Wi-Fi Control Panel v1.0.0
I (...) main:  slot ota_0 (usb-flashed), reset: power-on
W (...) wifi: SETUP MODE: join Wi-Fi 'ESP32-Setup-A1B2', then open http://192.168.4.1
```

The blue LED **blinks**, meaning "set me up".

### 7.5 First-time Wi-Fi setup

1. On your phone or laptop, join **`ESP32-Setup-XXXX`** (open network).
2. Open **`http://192.168.4.1`**.
3. Tap **Scan for networks**, pick your home Wi-Fi, enter its password, then **Save and connect**.
4. The board restarts and joins it. The monitor shows `connected, IP …` and `open http://esp32-panel.local`.

### 7.6 Use the control panel

Back on your home Wi-Fi, open **`http://esp32-panel.local`**, or the IP from
the monitor if `.local` doesn't resolve.

- Click **Breathe** and drag the slider: the LED follows live.
- Power-cycle the board: it comes back in the same mode (saved to NVS when you let go of the slider).
- Rename it to `desk`: now `http://desk.local` works.
- Press **BOOT** briefly: the LED toggles.

### 7.7 First over-the-air update

1. Change `version.txt` to `1.1.0`.
2. Run `idf.py build` (no USB needed).
3. In the page, choose `build/wifi_panel.bin`, then **Upload & install**.
4. Watch: *"v1.1.0 is on trial in ota_1… self-test running"*, then
   *"Success: v1.1.0 confirmed in ota_1."* v1.0.0 stays in `ota_0` as the backup.

### 7.8 Watch a broken update roll back

This build "forgets" to start its web server, so it fails its self-test.

1. Change `version.txt` to `1.2.0`.
2. Build it into a separate folder:
   ```powershell
   idf.py -B build-broken -D SDKCONFIG=build-broken/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.broken" build
   ```
3. Keep `idf.py -p COM5 monitor` open in a second window.
4. Upload **`build-broken/wifi_panel.bin`** from the page.
5. Watch the monitor:
   ```
   E main: FAULT INJECTION BUILD: web server NOT started (rollback demo)
   W ota:  NEW FIRMWARE ON TRIAL: self-test has 30 s
   E ota:  self-test FAILED (wifi=1 web=0): rolling back
   ... restart ...
   I main:  sub1 Wi-Fi Control Panel v1.1.0
   ```
6. The page reports *"The new firmware failed its self-test. Rolled back to v1.1.0"*.

### 7.9 Reset and recovery

| Want | Do |
|---|---|
| Forget Wi-Fi | Hold **BOOT** 5 s, or click **Forget Wi-Fi** in the page; the board restarts into setup mode |
| Saved Wi-Fi gone (router off, password changed) | Nothing to do: after 15 s it falls back to setup mode by itself |
| Wipe everything | `idf.py -p COM5 erase-flash`, then flash again (7.4) |

### 7.10 What the board tells you

| LED (GPIO2) | Meaning |
|---|---|
| blinking at full brightness | setup mode: join the `ESP32-Setup-…` hotspot |
| your chosen mode | normal operation |

| Serial monitor line | Meaning |
|---|---|
| `SETUP MODE: join Wi-Fi 'ESP32-Setup-…'` | no saved Wi-Fi, or it failed for 15 s |
| `connected, IP …` / `open http://….local` | joined your Wi-Fi |
| `NEW FIRMWARE ON TRIAL` | just updated; self-test running (30 s) |
| `self-test passed: firmware confirmed` | update kept |
| `self-test FAILED … rolling back` | update rejected; the previous firmware returns |

---

## 8. JSON API

Every POST needs the header `X-Panel: 1`. Bodies are form-encoded.

| Method + path | Body | Reply |
|---|---|---|
| `GET /api/status` | – | `{"ok":true,"name":..,"version":..,"partition":"ota_0","ota_state":"valid","uptime_s":..,"wifi":{..},"led":{..}}` |
| `POST /api/led` | `mode=breathe&brightness=40&save=1` | `{"ok":true,"mode":"breathe","brightness":40,"saved":true}` |
| `POST /api/name` | `name=desk` | `{"ok":true,"name":"desk"}` |
| `GET /api/scan` | – | `{"ok":true,"networks":[{"ssid":..,"rssi":-60,"secure":true}]}` |
| `POST /api/wifi` | `ssid=Home&pass=secret123` | saves, restarts |
| `POST /api/forget` / `POST /api/reboot` | – | restarts |
| `POST /api/ota` | raw `.bin` (`application/octet-stream`) | `{"ok":true,"partition":"ota_1","bytes":..}` |

Errors come back as `{"ok":false,"error":"..."}` with a 4xx/5xx status.

```powershell
curl.exe http://esp32-panel.local/api/status
```

```powershell
curl.exe -X POST -H "X-Panel: 1" -d "mode=blink&brightness=100" http://esp32-panel.local/api/led
```

**Why `X-Panel: 1`?** Without it, any web site you visit could make your
browser send a form to `http://esp32-panel.local/api/ota`. Browsers don't let
other sites add custom headers, so requiring one blocks that attack (CSRF).

---

## 9. Things worth noticing in the code

- **Never trust input.** Every form value goes through `panel_core/validate.c`,
  and settings read back from NVS are validated again (`settings.c`).
- **Wi-Fi names can contain anything**, even `<script>`. The pages use
  `textContent`, never `innerHTML`, and the firmware escapes JSON (`json_util.c`).
- **Flash wear.** Dragging the slider sends many requests but saves only once,
  on release (`save=1`).
- **Restarting politely.** `restart_later()` waits 1.5 s, so the HTTP reply reaches the browser first.
- **Streamed upload.** An 860 KB image never sits in RAM. It's written 4 KB at a time.
- **Check before switching.** `esp_ota_end()` verifies the image before
  `otadata` changes, so a damaged upload can't brick the board.

---

## 10. Tests and CI

| Suite | Command | Checks |
|---|---|---|
| form parsing (`form.c`) | `make -C tests` | 32 |
| JSON escaping (`json_util.c`) | ″ | 15 |
| validation (`validate.c`) | ″ | 45 |
| button debounce / long press (`button_fsm.c`) | ″ | 12 |
| LED modes and gamma (`led_curve.c`) | ″ | 39 |
| **Total** | | **143** |

**GitHub Actions** ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)) runs on every push and pull request:

| Job | What it does | Artifact |
|---|---|---|
| `host-tests` | builds and runs the unit tests with `-Wall -Wextra -Werror` | – |
| `firmware` | ESP-IDF **v5.4.4** build, normal + rollback demo | the four flash files + `flash_args` + the broken `wifi_panel.bin` |

The artifacts are exactly the files from [What to flash](#4-what-to-flash),
so you can flash a board straight from a CI run.

| What was verified | Result |
|---|---|
| Host unit tests (gcc, `-Werror`) | 143 checks, 0 failed |
| Firmware build, ESP-IDF 5.4.4 (Windows) | clean, no warnings; app 0xd6780 bytes (55% of slot free); bootloader fits |
| Rollback-demo build | builds; fault injection and rollback both enabled |
| ESP-IDF 6.x | not tested |
| Real ESP32 | **not tested yet** |

---

## 11. Limits

Fine for learning on a home network, but not production-ready:

| Limit | Why it matters | Fixed in |
|---|---|---|
| No login | anyone on your Wi-Fi can control and update the board | a later level |
| Plain HTTP | passwords and firmware travel unencrypted on the LAN | HTTPS / TLS level |
| Setup hotspot is open | during setup, someone nearby could see your Wi-Fi password | provisioning level |
| Firmware isn't signed | the board accepts any valid ESP32 app image | secure-boot level |

---

## 12. Troubleshooting

| Problem | Fix |
|---|---|
| `idf.py` not recognised / `idf-env` errors in the ESP-IDF shortcut | another tool set the `IDF_TOOLS_PATH` user variable to a different folder. Check with `echo $env:IDF_TOOLS_PATH`, then fix as shown below this table |
| No COM port appears | use a data cable; install the CP210x/CH340 driver |
| `Failed to connect to ESP32` | hold BOOT, tap EN, release BOOT while it says "Connecting…" |
| Setup page never lists my network | it's 5 GHz only; the ESP32 needs 2.4 GHz |
| `http://esp32-panel.local` doesn't open | use the IP from the monitor or your router's list; Android only partly supports `.local` |
| Upload says "not an ESP32 app image" | you picked `bootloader.bin` / `partition-table.bin`; pick `wifi_panel.bin` |
| A good update rolls back anyway | the self-test needs Wi-Fi within 30 s; the monitor shows `wifi=0` |
| Board boots into download mode | something holds GPIO0 low at reset (button, wiring) |
| `sdkconfig.defaults` changes ignored | delete `sdkconfig`, then rebuild |

To fix `IDF_TOOLS_PATH`, run this before starting ESP-IDF, using your own
install folder and the `-IdfId` from your shortcut's properties:

```powershell
$env:IDF_TOOLS_PATH = "C:\Espressif"; cd C:\Espressif; . .\Initialize-Idf.ps1 -IdfId <your-idf-id>
```

---

## 13. Experiments

1. Add a **restart counter** to the status card (an NVS counter, increased at every boot).
2. Add a fifth LED mode, `heartbeat`, in `led_curve.c`. Write its test first in `tests/test_led.c`.
3. Make the self-test stricter: also require at least 50 KB of free heap.
4. Draw the Wi-Fi signal as a live chart on a `<canvas>` from `/api/status`.

---

## 14. Contributing and license

See [CONTRIBUTING.md](CONTRIBUTING.md). Run `make -C tests` and a clean
`idf.py build` before opening a pull request, and keep the connection and
flash tables in sync with the code.

Released under the [MIT License](LICENSE).
