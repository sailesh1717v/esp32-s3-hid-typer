# Architecture & Communication Choice

## System overview

```
macOS Browser  --(HTTP: static files)-->  ESP32-S3 web server (port 80)
macOS Browser  <==(WebSocket: JSON commands/status)==>  ESP32-S3 (port 81)
ESP32-S3       --(USB HID keyboard reports)-->  macOS (native USB port)
```

The browser and the ESP32-S3 communicate over your local Wi-Fi network only.
The ESP32-S3 and the Mac are *also* connected by a USB cable — but that
cable carries HID keystrokes and (optionally) serial debug output, not the
web traffic. These are two entirely separate links.

## Communication architecture comparison

| Option | Latency | Reliability | Implementation effort | macOS compatibility | Security | Large text |
|---|---|---|---|---|---|---|
| **A. HTTP polling** | Poor (100s of ms per poll cycle) | OK, but wasteful | Low | Excellent (any browser) | Same as WS | Fine, one request |
| **B. WebSocket** | Low (~1-20 ms on LAN), persistent connection | Good — one persistent TCP connection, clean disconnect detection | Low-medium (mature libraries both sides) | Excellent — native browser API, no plugins | Plain-text by default (see below); token-gated here | Fine — one message, or can be chunked if needed |
| **C. Bluetooth (BLE)** | Higher (BLE GATT overhead, connection interval tuning) | Middling — BLE pairing/bonding on macOS is finicky and range-limited | High — GATT service/characteristic design, macOS CoreBluetooth quirks | Good but heavier to get right | Can be paired/encrypted, but adds complexity | Needs manual fragmentation, BLE MTU is small (typically ~185–512B) |
| **D. Web Serial** | Low | Good, but **requires the browser to talk directly over the USB cable**, which conflicts with this project's requirement of a Wi-Fi web app talking to the device — and Web Serial cannot share the same USB endpoint that's simultaneously acting as a HID device in the way this project needs | Medium | Chrome/Edge only — **not supported in Safari**, which is a real problem for "works well on macOS browsers" | N/A | Fine |
| **E. Plain HTTP request-per-command** | Medium (new TCP handshake per command) | OK for infrequent commands, poor for continuous progress updates | Low | Excellent | Same considerations as WS | Fine |

## Chosen architecture: **WebSocket over local Wi-Fi (Option B)**, with HTTP used only to serve the static web app files

**Why:**
- **Latency:** A WebSocket is a single persistent TCP connection; commands
  (Start/Pause/Stop) and status updates (progress %, WPM, state) travel
  with only a few milliseconds of overhead on a local network, versus HTTP
  polling which either lags (long poll interval) or wastes bandwidth/CPU
  (short poll interval).
- **Reliability:** The connection is stateful, so both sides know
  immediately when the link drops (`WStype_DISCONNECTED` fires on the
  firmware; `ws.onclose` fires in the browser) — this is what lets the
  state machine safely transition to `DISCONNECTED` and stop typing rather
  than continuing blind.
- **Ease of implementation:** The `links2004/WebSockets` Arduino library is
  a mature, widely-used ESP32 WebSocket server, and the browser's built-in
  `WebSocket` API needs no extra libraries at all.
- **macOS compatibility:** Native `WebSocket` JS API works in Safari,
  Chrome, and Firefox on macOS with zero configuration. (Web Serial, by
  contrast, does not work in Safari at all, which ruled out Option D given
  the brief's requirement that the interface "work well on macOS
  browsers.")
- **Handling large text:** A single WebSocket text frame comfortably carries
  the project's `MAX_TEXT_LENGTH` (20,000 characters ≈ 20 KB), well under
  typical WebSocket frame/library limits. The firmware also validates
  length before accepting the job (see `typing_engine.cpp`), so an
  oversized paste is rejected with a clear error rather than silently
  truncated or crashing the device.

**Why not Bluetooth:** BLE would avoid needing Wi-Fi at all, but macOS BLE
pairing adds a manual pairing step, GATT characteristic size limits would
require manually chunking any text over a few hundred bytes, and the
brief's architecture diagram explicitly calls for a Wi-Fi-connected web
interface — a local IP-based approach is the more direct fit and was
called out as "prefer a local Wi-Fi architecture if appropriate."

## Security model — and its real limits

This project intentionally targets your **private LAN**, not the public
internet:

- The ESP32-S3 joins your existing Wi-Fi network as a normal client
  (station mode). It does **not** open its own access point or expose
  itself beyond your router.
- Every WebSocket command must be preceded by a matching
  `{"type":"auth","token":"..."}` message using the shared `AUTH_TOKEN`
  from `config.h`. Unauthenticated messages are rejected before they reach
  the command dispatcher.
- **Be clear-eyed about what this token does and doesn't do:** plain
  `ws://` (not `wss://`) traffic is unencrypted, so this token stops casual
  or accidental use by another device on your network, but it is **not**
  cryptographically strong protection against a determined attacker who
  can already sniff your LAN traffic. Do not port-forward ports 80/81 on
  your router to the public internet — this project is designed to be used
  only on a trusted local network.
- On disconnect mid-job, the firmware fails safe: it releases all held
  keys and stops rather than continuing to type unattended.
