# ESP32-S3 HID Typer

A local automation tool: type or paste text into a web page on your Mac,
and a 7Semi **ESP32-S3-WROOM-1-N16R8** board connected over USB types it
for you as a real USB HID keyboard — useful for automated form-filling in
your own test environments, accessibility workflows, repetitive data
entry, and similar legitimate personal/testing automation.

**This project does not implement, and must not be used for, anything
that bypasses anti-cheat, anti-bot, or copy/paste-restriction systems.**
It types text visibly and at a configurable, honest WPM — it does not try
to disguise itself as human input to defeat detection.

## Contents

- [Project Structure](#project-structure)
- [Libraries](#libraries-used-all-real-verified-library-names)
- [Typing Engine and Text Handling](#typing-engine-hid-and-text-handling-notes)
- [State Machine](#state-machine)
- [Flashing Instructions](#flashing-instructions)
- [macOS Setup](#macos-setup)
- [Testing](#testing)
- [Troubleshooting](#troubleshooting)
- [Quick Start](#quick-start)


```
macOS Browser → Web Interface (Wi-Fi) → ESP32-S3 Typing Engine → USB HID → macOS
```

See `documentation/architecture.md` for the full communication-architecture
comparison and rationale, and `documentation/hardware.md` for the hardware
verification this project is built on.

## Project structure

```
project/
├── firmware/
│   ├── platformio.ini      # Build config — board, flash/PSRAM, USB mode, libraries
│   ├── src/
│   │   ├── main.cpp            # Entry point, wires all modules together
│   │   ├── config.h             # Wi-Fi credentials, token, WPM defaults, limits
│   │   ├── state_machine.h/.cpp  # IDLE→CONNECTED→READY→TYPING→... state machine
│   │   ├── hid_keyboard.h/.cpp    # USB HID keyboard output (TinyUSB/USBHIDKeyboard)
│   │   ├── typing_engine.h/.cpp    # WPM timing, UTF-8 decode, validation, tick()
│   │   ├── command_parser.h/.cpp    # JSON WebSocket protocol + dispatch
│   │   ├── web_server.h/.cpp         # HTTP static file server + WebSocket server
│   │   ├── wifi_manager.h/.cpp        # Wi-Fi STA connect + auto-reconnect
│   │   └── error_handling.h/.cpp       # Centralized logging
│   └── data/                # Copy of web/ — uploaded to LittleFS ("Upload Filesystem Image")
├── web/
│   ├── index.html           # Source of truth for the web app (copy into firmware/data/ if you edit it)
│   ├── style.css
│   └── app.js
├── documentation/
│   ├── hardware.md          # USB port identification & HID capability verification
│   ├── architecture.md      # Communication method comparison & security model
│   ├── testing.md           # 14-step test procedure
│   └── troubleshooting.md
└── README.md                 # This file
```

## Libraries used (all real, verified library names)

| Library | Purpose |
|---|---|
| `USB.h` / `USBHIDKeyboard.h` | Built into the `espressif/arduino-esp32` core. Provides the native USB HID keyboard interface on top of TinyUSB. |
| `links2004/WebSockets` | WebSocket server for the browser↔device control channel. |
| `bblanchon/ArduinoJson` | JSON parsing/serialization for the command protocol. |
| `LittleFS` / `WebServer.h` | Built into the Arduino-ESP32 core. Serve the static web app and hold its files in flash. |
| `ESPmDNS.h` | Built-in. Lets the device answer to `esp32-typer.local` (macOS Bonjour support is built in, no install needed). |

## Typing engine, HID, and text-handling notes

- WPM → per-character delay uses the standard convention of a 5-character
  average word length: `ms/char = 60000 / (wpm × 5)`.
- Natural pauses: +220 ms after `. ! ?`, +90 ms after `, ; :`, +350 ms
  after a newline (`config.h`: `SENTENCE_PAUSE_MS`, `CLAUSE_PAUSE_MS`,
  `PARAGRAPH_PAUSE_MS`). These exist purely to avoid a robotic
  constant-interval keystroke pattern for a nicer-feeling local tool — they
  are not designed to, and do not attempt to, evade any bot/automation
  detection system.
- **Unicode/HID limitation, stated plainly:** a standard HID keyboard
  report can only represent what a physical US keyboard's keys can
  produce — printable ASCII (0x20–0x7E), Tab, and Enter. Accented
  characters (é, ñ, ü), emoji, and non-Latin scripts (中文, العربية, …)
  are **not** representable this way and are **not** silently mangled:
  `typing_engine.cpp`'s `validate()` scans the whole text first and
  **rejects the entire job with a specific error** (character + position)
  before anything is typed, per the project's "never silently produce
  incorrect characters" requirement. If you need international character
  support, macOS Unicode-input tricks (e.g. holding Option, or the Unicode
  Hex Input source) are outside what a standard HID report can drive and
  are intentionally out of scope here.
- The firmware assumes your **Mac's active keyboard input source is U.S.**
  — HID usage codes are layout-agnostic on the wire, but the *host*
  decides what character a given code means, so a non-US active input
  source will visibly shift the output even though the firmware sent the
  "correct" US-layout codes.

## State machine

```
IDLE → CONNECTED → READY → TYPING ⇄ PAUSED
                              │        │
                              ├──→ COMPLETED
                              ├──→ STOPPED ←────┘
                              └──→ DISCONNECTED
ANY STATE → ERROR
```
Implemented in `state_machine.cpp` as an explicit allow-list of legal
transitions — anything not listed is rejected, which is what stops
duplicate/conflicting Start commands and accidental restarts at the
protocol level, not just in the UI.

---

## Flashing Instructions

1. Install [PlatformIO](https://platformio.org/) (either the VS Code
   extension, or PlatformIO Core via `pip install platformio
   --break-system-packages` if you prefer the CLI).
2. Open the `firmware/` folder as a PlatformIO project.
3. Edit `firmware/src/config.h`: set `WIFI_SSID`, `WIFI_PASSWORD`, and
   change `AUTH_TOKEN` to something private.
4. Connect the board's **native USB port** to your Mac (the one wired to
   the ESP32-S3's own USB peripheral — see `documentation/hardware.md` if
   unsure which port that is; either port usually works for flashing, but
   the native port is required afterward for HID).
5. Build + upload firmware:
   ```
   cd firmware
   pio run -t upload
   ```
6. Upload the web app filesystem image (separate step — this puts
   `index.html`/`style.css`/`app.js` onto the board's flash):
   ```
   pio run -t uploadfs
   ```
7. Open the serial monitor to confirm boot and grab the IP address:
   ```
   pio device monitor
   ```

## macOS Setup

1. **USB connection:** native USB port on the board → USB-C cable → Mac.
2. **Drivers:** none required. The ESP32-S3's native USB HID and CDC
   interfaces are both USB-standard device classes that macOS supports
   natively — no kernel extension or third-party driver needed. (If you
   also ever use the CH343 UART/COM port for flashing, macOS 11+ includes
   a built-in CH34x-family driver; still no install needed on recent
   macOS.)
3. **Special configuration:** the first time the HID interface enumerates,
   macOS may show a "keyboard setup assistant" prompt — you can dismiss it
   or step through it; it doesn't affect functionality either way.
4. **How it appears:** System Information → USB will show the device;
   `system_profiler SPUSBDataType` from Terminal will list it as well. It
   also appears in System Settings → Keyboard's list of connected
   keyboards once macOS finishes enumeration.
5. **Identify the correct interface:** if in doubt which port is which,
   run TEST 1 and TEST 2 in `documentation/testing.md` — plug in one port
   at a time and watch what changes in System Information → USB.
6. **Test HID functionality:** open TextEdit (Format → Make Plain Text)
   and work through the test procedure below.

## Testing

Full 14-step procedure: see `documentation/testing.md`.

## Troubleshooting

Full troubleshooting guide, with commands: see
`documentation/troubleshooting.md`.

---

## Quick Start

1. Install **PlatformIO** (VS Code extension, or `pip install platformio
   --break-system-packages`).
2. Connect the ESP32-S3's **native USB port** to your Mac with a USB-C
   data cable.
3. Select **`esp32-s3-devkitc-1`** board (already set in
   `firmware/platformio.ini` — nothing to change here).
4. Select the correct **USB port**: run `pio device list` and pick the
   `/dev/cu.usbmodemXXXX` entry (native) for flashing+HID, or
   `/dev/cu.wchusbserial-XXXX`/`/dev/cu.usbserial-XXXX` (CH343 UART) if
   flashing over native USB is ever unreliable.
5. **Flash firmware:** in `firmware/`, run `pio run -t upload`.
6. **Connect ESP32-S3 to Wi-Fi:** already configured via
   `WIFI_SSID`/`WIFI_PASSWORD` in `firmware/src/config.h` before flashing —
   confirm success with `pio device monitor` (look for the printed IP
   address).
7. **Open** the web app: run `pio run -t uploadfs` once, then in Safari or
   Chrome on your Mac go to `http://esp32-typer.local` (or the IP address
   from step 6).
8. **Test HID in TextEdit:** open TextEdit, switch to Plain Text, and work
   through TEST 1–10 in `documentation/testing.md`.
9. **Start the local web application:** it's already being served by the
   ESP32-S3 itself — just keep the browser tab from step 7 open, enter
   your `AUTH_TOKEN` from `config.h` into the "Device token" field, and
   click **Connect**.
10. **Test typing:** put some text in the box, set a WPM, click **Start**,
    watch it type into TextEdit.
11. **Test pause/resume:** click **Pause** mid-job, confirm it stops
    immediately; click **Resume**, confirm it continues correctly.
12. **Test stop:** start another job and click **Stop**; confirm it halts
    immediately and no keys are left "stuck."
