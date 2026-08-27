# Troubleshooting

## ESP32 not detected at all
- Try a different USB-C cable — some cables are power-only and carry no
  data lines.
- Confirm you're plugged into a port on the board (both ports usually
  work for a basic "device gets power" check, but only the native port
  carries data for HID).
- `system_profiler SPUSBDataType | grep -A 5 -i "esp32\|CH34\|USB JTAG"` in
  Terminal to see exactly what macOS enumerated.

## USB HID not appearing (device shows up, but not as a keyboard)
- Confirm `platformio.ini` build flags are actually applied:
  `ARDUINO_USB_MODE=1` and `ARDUINO_USB_CDC_ON_BOOT=1`. If you built with
  Arduino IDE instead of PlatformIO, the equivalent is **Tools → USB Mode
  → "USB-OTG (TinyUSB)"** and **Tools → USB CDC On Boot → "Enabled"**.
- Confirm you're plugged into the **native USB port**, not the UART/COM
  port — the UART bridge chip physically cannot present HID.
- Give it 2–3 seconds after boot; `hid.begin()` includes a short
  enumeration delay.
- Fully unplug and replug the cable after flashing (a re-enumeration is
  sometimes needed after the USB mode changes).

## Incorrect USB port used for flashing
- If `pio run -t upload` can't find/open the port, try the **other** USB
  port — the CH343 UART bridge is generally the more bulletproof port for
  *flashing* (it has proper auto-reset), while the native port sometimes
  needs a manual BOOT-button-held reset to enter download mode, especially
  right after a HID firmware is running (the OS may have it "locked" as a
  HID device).
- Manual bootloader entry: hold **BOOT**, tap **RESET**, release **BOOT**,
  then start the upload.

## Flashing failure
- `esptool.py` errors like "Failed to connect" almost always mean the
  board isn't in download mode — see the manual BOOT/RESET sequence above.
- Try a lower upload speed by adding `upload_speed = 115200` to
  `platformio.ini` if a fast cable/hub is unreliable.

## Boot mode problems
- If the board keeps rebooting: check `Serial` output at 115200 baud
  (`pio device monitor`) — the watchdog (`WATCHDOG_TIMEOUT_S` in
  `config.h`) will reset the board if any loop iteration blocks for more
  than 30 seconds, which is a deliberate fail-safe, not a bug, but it
  means something upstream hung.

## Compilation errors
- `USBHIDKeyboard.h: No such file or directory` → you're building for a
  target without `SOC_USB_OTG_SUPPORTED` (e.g. accidentally selected a
  plain ESP32 or ESP32-C3 board). Confirm
  `board = esp32-s3-devkitc-1` in `platformio.ini`.
- Missing `WebSockets.h` / `ArduinoJson.h` → run `pio pkg install` in the
  `firmware/` directory to fetch `lib_deps`.
- LittleFS mount errors at runtime (not compile time) → see "Web UI loads
  blank / 404" below.

## Wi-Fi failure
- Double-check `WIFI_SSID` / `WIFI_PASSWORD` in `config.h` — the firmware
  logs an explicit warning at boot if you left the placeholder values in
  place.
- The ESP32-S3 only supports 2.4 GHz Wi-Fi — if your router broadcasts a
  5 GHz-only SSID, connect it to the 2.4 GHz band/SSID instead.
- Watch `pio device monitor` output at boot for the connection attempt log.

## WebSocket failure ("WebSocket: disconnected — retrying…" never clears)
- Confirm the "Device address" field in the web UI matches the IP printed
  in `pio device monitor` at boot, or try `esp32-typer.local` (requires
  Bonjour/mDNS, built into macOS, no install needed).
- Confirm your Mac and the ESP32-S3 are on the **same** Wi-Fi network/VLAN
  (some routers isolate guest networks from each other — "client/AP
  isolation" — which blocks this kind of LAN traffic).
- Confirm port 81 isn't blocked by a firewall/VPN on your Mac.

## Web UI loads blank / 404 on every file
- This means LittleFS never got a filesystem image. Run the
  **"Upload Filesystem Image"** step (PlatformIO sidebar → Platform →
  Upload Filesystem Image, or `pio run -t uploadfs`) — this is separate
  from uploading the firmware itself, and uploads the contents of
  `firmware/data/` (copies of the files in `web/`).

## Incorrect keyboard characters / keyboard layout mismatch
- This firmware assumes your **Mac's active input source is set to U.S.**
  (System Settings → Keyboard → Input Sources). `USBHIDKeyboard` sends
  HID *usage codes* for a US-QWERTY layout; if macOS is interpreting those
  codes with a different layout active (e.g. AZERTY, German QWERTZ), the
  characters that appear will be shifted/wrong even though the firmware
  behaved correctly — this is expected, not a bug, and is documented in
  the main README's Unicode/layout limitations section.

## HID report problems (repeated, dropped, or stuck keys)
- Stuck modifier (e.g. everything types as if Shift is held): confirm
  `_hid.releaseAll()` is being reached — this is called automatically on
  Pause and Stop; if you interrupted the board mid-keystroke via power
  loss, unplug/replug to force the host to clear the HID report.
- Dropped/repeated characters at high WPM: try a lower WPM first to
  isolate whether it's a timing issue (unlikely below ~200 WPM) versus a
  cable/connection issue.

## Unexpected resets
- Check `pio device monitor` for a stack trace right before the reset —
  `monitor_filters = esp32_exception_decoder` in `platformio.ini` will
  symbolize it for you.
- A reset exactly at `WATCHDOG_TIMEOUT_S` (30s) into a state means
  something blocked the main loop; the typing engine and web server are
  both written to never call blocking `delay()` inside `loop()`, so this
  usually points at a Wi-Fi driver issue rather than application code.
