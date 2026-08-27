// ============================================================================
// hid_keyboard.h — USB HID keyboard output
//
// Thin, well-documented wrapper around the Arduino-ESP32 core's
// USBHIDKeyboard class (built on TinyUSB). This is the ONLY module that
// talks to USB HID directly.
//
// IMPORTANT HARDWARE NOTE:
// USBHIDKeyboard only works when the sketch is built with the native USB
// port in "USB-OTG (TinyUSB)" mode (ARDUINO_USB_MODE=1 in platformio.ini)
// AND the board is connected to the Mac via the port wired to the S3's
// native USB peripheral (D+/D-), not the CH343 UART bridge port. See
// documentation/hardware.md.
// ============================================================================
#pragma once

#include <Arduino.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <esp_event.h>

// Result of attempting to classify/send one character.
enum class CharSupport : uint8_t {
    SUPPORTED,          // Directly representable as a US-QWERTY HID report
    UNSUPPORTED          // Not representable; caller must decide fallback/reject
};

class HidKeyboardOutput {
public:
    HidKeyboardOutput();

    // Must be called once from setup(). Brings up the native USB stack and
    // the HID keyboard interface, and blocks briefly to give macOS time to
    // enumerate the composite device (HID + CDC).
    void begin();

    // True once the host (Mac) has completed USB enumeration and mounted
    // the HID interface. Before this is true, key reports are not sent.
    bool isMounted() const;

    // Classifies a single Unicode code point (as produced by decoding the
    // incoming UTF-8 text) against what a standard US-QWERTY HID keyboard
    // can represent. ASCII 0x09 (tab), 0x0A (newline), and printable ASCII
    // 0x20-0x7E are SUPPORTED. Everything else -- accented characters,
    // symbols outside US-QWERTY, emoji, CJK, etc. -- is UNSUPPORTED.
    static CharSupport classify(uint32_t codepoint);

    // Sends one supported ASCII character (already validated by classify())
    // as a HID key press + release. Handles shift automatically for
    // uppercase letters and shifted symbols via the underlying library.
    void sendChar(char asciiChar);

    // Convenience helpers for named special keys used by the typing engine
    // and command parser (e.g. explicit "\n" -> Enter, "\t" -> Tab).
    void sendEnter();
    void sendTab();
    void sendBackspace();

    // Releases all keys and modifiers immediately. Called on Stop/Pause and
    // on error, so a stuck modifier key can never be left "held" on the
    // host.
    void releaseAll();

private:
    USBHIDKeyboard _keyboard;
    bool _begun;

    // Tracks USB mount/unmount via the core's USB event callback rather
    // than USBHIDKeyboard::isConnected() (that method is only present on
    // newer Arduino-ESP32 cores; the ARDUINO_USB_EVENTS callback used here
    // is available on the older core installed by default via
    // PlatformIO, so this works either way).
    static volatile bool s_mounted;
    static void usbEventCallback(void* arg, esp_event_base_t eventBase, int32_t eventId, void* eventData);
};
