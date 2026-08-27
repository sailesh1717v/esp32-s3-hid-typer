#include "hid_keyboard.h"

volatile bool HidKeyboardOutput::s_mounted = false;

void HidKeyboardOutput::usbEventCallback(void* arg, esp_event_base_t eventBase, int32_t eventId, void* eventData) {
    // ARDUINO_USB_EVENTS fires ARDUINO_USB_STARTED_EVENT once the host has
    // completed enumeration, and ARDUINO_USB_STOPPED_EVENT /
    // ARDUINO_USB_SUSPEND_EVENT when the link goes away (cable unplugged,
    // host asleep, etc.). This event set has been present since USB
    // support was first added to the Arduino-ESP32 core, so it works
    // whether PlatformIO installed an older or newer core version.
    if (eventBase == ARDUINO_USB_EVENTS) {
        switch (eventId) {
            case ARDUINO_USB_STARTED_EVENT:
            case ARDUINO_USB_RESUME_EVENT:
                s_mounted = true;
                break;
            case ARDUINO_USB_STOPPED_EVENT:
            case ARDUINO_USB_SUSPEND_EVENT:
                s_mounted = false;
                break;
            default:
                break;
        }
    }
}

HidKeyboardOutput::HidKeyboardOutput() : _begun(false) {}

void HidKeyboardOutput::begin() {
    if (_begun) return;

    USB.onEvent(ARDUINO_USB_EVENTS, HidKeyboardOutput::usbEventCallback);

    // USB.begin() brings up the composite USB device (HID + CDC, because
    // ARDUINO_USB_CDC_ON_BOOT=1 is set in platformio.ini). Keyboard.begin()
    // registers the HID keyboard interface descriptor before enumeration.
    _keyboard.begin();
    USB.begin();

    // Give the host time to enumerate. This is a fixed startup delay, not
    // a polling loop, so it only affects boot time, not typing latency.
    delay(2000);

    _begun = true;
}

bool HidKeyboardOutput::isMounted() const {
    return s_mounted;
}

CharSupport HidKeyboardOutput::classify(uint32_t codepoint) {
    if (codepoint == '\n' || codepoint == '\t') return CharSupport::SUPPORTED;
    if (codepoint >= 0x20 && codepoint <= 0x7E) return CharSupport::SUPPORTED;
    return CharSupport::UNSUPPORTED;
}

void HidKeyboardOutput::sendChar(char asciiChar) {
    // USBHIDKeyboard::write() takes a US-QWERTY ASCII byte, determines
    // whether Shift is required (e.g. 'A', '!', '{'), presses the
    // modifier + key, then releases both. This is the library's own
    // ASCII-to-HID-usage translation table (KeyboardLayout_en_US),
    // installed via _keyboard.begin() in HidKeyboardOutput::begin().
    _keyboard.write((uint8_t)asciiChar);
}

void HidKeyboardOutput::sendEnter() {
    _keyboard.write(KEY_RETURN);
}

void HidKeyboardOutput::sendTab() {
    _keyboard.write(KEY_TAB);
}

void HidKeyboardOutput::sendBackspace() {
    _keyboard.write(KEY_BACKSPACE);
}

void HidKeyboardOutput::releaseAll() {
    _keyboard.releaseAll();
}
