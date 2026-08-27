# Hardware Verification — 7Semi ESP32-S3-WROOM-1-N16R8

This document answers, with sourcing, the hardware questions that must be
settled before any firmware is written.

## 1. Architecture

The 7Semi board uses the **ESP32-S3-WROOM-1-N16R8** module: an ESP32-S3
(Xtensa LX7 dual-core) with **16 MB of external Flash** and **8 MB of
PSRAM**, plus Wi-Fi (802.11 b/g/n) and Bluetooth LE. The "N16R8" suffix is
Espressif's own naming for flash/PSRAM size on the WROOM-1 module family.

Critically, **the ESP32-S3 has a native, built-in USB OTG 1.1 peripheral**
wired directly to two chip pins (GPIO19 = D-, GPIO20 = D+ on this module).
This is a real USB device controller inside the silicon — not a USB-to-
serial adapter chip — which is what makes USB HID possible at all. (This
distinguishes the S3 from the original ESP32 and the ESP32-C3, neither of
which has this peripheral, which is exactly why the project brief is right
to insist we not substitute those parts.)

## 2. Two USB-C ports — which does what

Every board in this "N16R8 devkit" family (7Semi's included — it is a
common reference design shared by many vendors) exposes **two USB-C
connectors** wired to two *different* things on the module:

| Port | Wired to | Chip | Typical macOS name |
|---|---|---|---|
| **UART / COM port** | A USB-to-serial bridge chip (CH343P) that talks to the ESP32-S3's UART0 pins | CH343P (WCH) | `/dev/cu.wchusbserial-XXXX` or `/dev/cu.usbserial-XXXX` |
| **USB / Native port** | The ESP32-S3's own internal USB OTG peripheral (GPIO19/20, D-/D+) directly | ESP32-S3 silicon | `/dev/cu.usbmodemXXXX` |

This is confirmed by the board's own documentation family (the same
reference design is sold under several brand names): "It is equipped with
two USB ports, one is a hardware USB to serial port (CH343P WCH), and the
other is the ESP32-S3 USB port." Community write-ups of the same devkit
describe it the same way: the "COM" port goes through the CH343 bridge and
has auto-reset support for flashing tools; the native "USB" port comes
"straight out of the SoC (USB-CDC/HID/JTAG)."

**Answer to the brief's core question: the two ports are NOT
interchangeable, and only one of them can become a HID keyboard.**

- The **UART/COM port** can only ever look like a serial adapter to your
  Mac. It is physically incapable of USB HID, because it isn't connected to
  the chip's USB peripheral at all — it's a completely separate chip that
  only speaks UART framing.
- The **native USB port** is the one connected to the ESP32-S3's actual USB
  hardware. This is the port that must be plugged into your Mac for HID
  keyboard functionality, and it is also usable for flashing.

## 3. Can this board function as a USB HID keyboard? Yes — with two conditions

1. **Physical condition:** the Mac's cable must go into the **native USB
   port**, not the UART/COM port.
2. **Firmware/build condition:** the ESP32-S3's USB peripheral must be
   configured in **"USB-OTG (TinyUSB)"** mode rather than left in its
   default "USB-Serial/JTAG" console mode. In `platformio.ini` this project
   sets:
   ```
   -D ARDUINO_USB_MODE=1
   -D ARDUINO_USB_CDC_ON_BOOT=1
   ```
   `ARDUINO_USB_MODE=1` routes the native USB peripheral to the TinyUSB
   stack (which is what makes `USBHIDKeyboard` available at all — this
   class is compiled out entirely if the target doesn't have
   `SOC_USB_OTG_SUPPORTED`, and it needs `CONFIG_TINYUSB_HID_ENABLED`,
   which this mode turns on). `ARDUINO_USB_CDC_ON_BOOT=1` additionally
   keeps a USB-serial console alive on the *same* port so you can still see
   `Serial.print()` debug output — the port becomes a **composite USB
   device** (HID + CDC) rather than losing the console entirely.

   If you instead leave the board in its default mode ("USB-Serial/JTAG"),
   the native port behaves as a plain debug console and **cannot** enumerate
   as HID — this is a firmware/menuconfig choice, not a hardware
   limitation, but it's a mandatory one to get right.

## 4. Correct connection to the Mac

Connect a USB-C cable from your Mac directly to the port on the board
**labeled for native USB / OTG** (on this reference design, check silkscreen
— it's commonly the port closer to the antenna/RGB LED and NOT the one
next to the CH343 chip; if unlabeled, the reliable way to confirm is
Testing Procedure Test 1/2 in `documentation/testing.md`, which identifies
each port by how it appears in macOS).

You do not need a USB hub, and you do not need the board to be
"self-powered" via a separate supply for this project — bus power from the
Mac is sufficient for the ESP32-S3 plus Wi-Fi.

## 5. Board-specific configuration required

- `platformio.ini` in this project already sets `board = esp32-s3-devkitc-1`
  (a generic ESP32-S3 devkit definition whose pin mapping and boot-strapping
  behavior matches this reference design closely enough that no custom
  board JSON file is needed), plus the 16 MB flash / 8 MB octal-PSRAM
  settings (`board_build.flash_mode = qio`, `board_build.psram_type = opi`,
  `board_upload.flash_size = 16MB`, `board_build.partitions =
  default_16MB.csv`).
- No additional strapping, jumpers, or soldering is required on the 7Semi
  board for this project — both USB-C ports are populated and functional
  out of the box on this reference design family.
- The board's BOOT button (GPIO0) and RESET are only needed if the CH343
  auto-reset circuit ever fails to put the board into download mode
  automatically — see `documentation/troubleshooting.md`.

## 6. What we are NOT assuming

- We are not assuming both ports are the same.
- We are not assuming HID "just works" without the TinyUSB build mode.
- We are not assuming the board can act as a USB **host** for the purposes
  of this project (the S3 technically has USB Host/OTG capability, but this
  project only uses **Device** mode — the ESP32-S3 presents itself *to* the
  Mac as a keyboard, it does not accept a keyboard plugged into it).
- We are not substituting an ESP32-WROOM-32 or ESP32-C3, both of which lack
  a native USB peripheral entirely and cannot do USB HID at all.
