# Testing Procedure

Work through these tests **in order**. Each one builds confidence in the
layer below it — don't skip ahead if an earlier test fails.

Use **TextEdit** (plain text mode: Format → Make Plain Text) as the typing
target for every test below, exactly as the brief specifies, so you're
never fighting a rich-text editor's autocorrect while diagnosing HID
issues.

## TEST 1 — ESP32-S3 detection
1. Connect the board's **native USB port** (not the UART/COM port) to your
   Mac.
2. Open **System Information → USB** (or `system_profiler SPUSBDataType` in
   Terminal).
3. Expect to see a device enumerate — before HID firmware is flashed, the
   default ESP32-S3 factory firmware typically shows up as a
   USB-Serial/JTAG device. This confirms the physical port/cable/chip are
   good, independent of your firmware.

## TEST 2 — USB HID enumeration (after flashing this project's firmware)
1. Flash the firmware (see the "START HERE" section in the main README).
2. Reconnect/power-cycle if needed.
3. In System Information → USB, you should now see **two** logical
   interfaces on the native port: a HID keyboard interface and a CDC
   serial interface (because `ARDUINO_USB_CDC_ON_BOOT=1` keeps the debug
   console alive as a composite device).
4. On **System Settings → Keyboard**, macOS often shows a one-time "new
   keyboard detected" prompt the first time a HID keyboard enumerates —
   seeing this prompt is a strong positive signal.

## TEST 3 — Single key
1. Open TextEdit, click into a blank document.
2. Use the web app's text box, type a single character, e.g. `a`, click
   Start.
3. Confirm exactly one `a` appears.

## TEST 4 — Alphabet
Type `abcdefghijklmnopqrstuvwxyz` and confirm all 26 letters appear in
order with no drops or repeats.

## TEST 5 — Numbers
Type `0123456789` and confirm all digits appear correctly (this also
exercises the Shift-key logic on adjacent symbol rows, since number-row
symbols share keys with digits on a US layout).

## TEST 6 — Spaces
Type `a b c d e` and confirm single spaces between each letter (no
doubled/dropped spaces — a common symptom of key-repeat timing issues).

## TEST 7 — Capital letters
Type `AbCdEf` and confirm correct capitalization — this exercises the
Shift modifier press/release pairing in `hid_keyboard.cpp`.

## TEST 8 — Punctuation
Type `.,;:!?'"()-_/\@#$%^&*+=` and confirm every character matches,
including the shifted symbols.

## TEST 9 — Newlines
Type two lines separated by pressing Enter in the web textarea and confirm
TextEdit shows two separate paragraphs (Enter key correctly mapped, plus
the paragraph pause is audible/visible as a longer gap).

## TEST 10 — Long text
Paste ~2,000 characters (a few paragraphs) and confirm the whole thing
arrives correctly and the progress bar / ETA update smoothly throughout.

## TEST 11 — Pause/resume
Start a long text, click **Pause** partway through, confirm typing stops
immediately (no characters continue appearing), wait a few seconds, click
**Resume**, confirm typing continues from exactly where it left off with
no repeated or skipped characters.

## TEST 12 — Stop
Start a long text, click **Stop** partway through, confirm typing halts
immediately, all modifier keys are released (test by typing something
manually right after — it should type normally, not stay "shifted"), and
the UI returns to a state where Start is available again.

## TEST 13 — Disconnect/reconnect (USB)
While idle (not typing), unplug the native USB cable, confirm the web
UI's "HID" pill shows not-mounted, reconnect, confirm it returns to
"ready" within a couple of seconds without needing a page reload.

## TEST 14 — Wi-Fi reconnect
Start the ESP32-S3, let the web UI connect, then temporarily disable Wi-Fi
on your router (or move the ESP32-S3 out of range) for ~15 seconds, then
restore it. Confirm the firmware reconnects on its own (`wifi_manager.cpp`
retries every `WIFI_RECONNECT_INTERVAL_MS`) and the web UI's WebSocket
reconnects automatically (`app.js` retries every 3 seconds) without a
manual reset.
