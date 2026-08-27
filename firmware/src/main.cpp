// ============================================================================
// main.cpp — Entry point. Wires every module together and drives the
// non-blocking main loop.
//
// Boot sequence:
//   1. Serial (USB-CDC, same native port as HID — composite device)
//   2. USB HID keyboard interface
//   3. Wi-Fi (station mode, joins your existing network)
//   4. HTTP + WebSocket servers (serving the web app, accepting commands)
//
// The loop() function never calls delay() for anything related to typing —
// see typing_engine.cpp's tick(). This keeps the WebSocket connection alive
// and responsive to Pause/Stop even while a long text is being typed.
// ============================================================================
#include <Arduino.h>
#include <esp_task_wdt.h>
#include <esp_idf_version.h>

#include "config.h"
#include "error_handling.h"
#include "state_machine.h"
#include "hid_keyboard.h"
#include "typing_engine.h"
#include "command_parser.h"
#include "wifi_manager.h"
#include "web_server.h"

StateMachine stateMachine;
HidKeyboardOutput hid;
TypingEngine typingEngine(hid, stateMachine);
CommandProcessor commandProcessor(stateMachine, typingEngine, hid);
WifiManager wifiManager;
AppWebServer webServer(commandProcessor, stateMachine);

unsigned long lastStatusBroadcast = 0;

void setup() {
    Serial.begin(115200);
    delay(300);
    ErrorLog::info("Main", "Booting ESP32-S3 HID Typer...");

    // Watchdog: if any module hangs (e.g. a blocking call sneaks in), the
    // board resets itself rather than sitting frozen with keys possibly
    // stuck down. releaseAll() cannot run after a hard reset, which is why
    // sendCodepoint()/tick() are written to never block.
    //
    // The watchdog init signature changed between ESP-IDF major versions
    // (struct-based config in IDF 5.x vs. a simple (timeout, panic) call
    // in IDF 4.x, which is what the Arduino-ESP32 core PlatformIO installs
    // by default is built on). This handles both so the same source
    // compiles regardless of which core version got installed.
#if ESP_IDF_VERSION_MAJOR >= 5
    esp_task_wdt_config_t wdtConfig = {
        .timeout_ms = WATCHDOG_TIMEOUT_S * 1000,
        .idle_core_mask = 0,
        .trigger_panic = true
    };
    esp_task_wdt_init(&wdtConfig);
#else
    esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);
#endif
    esp_task_wdt_add(NULL);

    // 1) USB HID must be brought up early and stays up for the whole
    //    session — see hardware.md for why this requires the native USB
    //    port and USB-OTG/TinyUSB build mode.
    hid.begin();
    ErrorLog::info("Main", "USB HID keyboard interface started.");

    // 2) Wi-Fi
    if (strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) {
        ErrorLog::error("Main", "WIFI_SSID/WIFI_PASSWORD still at placeholder values in config.h.");
    }

    bool wifiOk = wifiManager.begin(WIFI_SSID, WIFI_PASSWORD);
    if (wifiOk) {
        ErrorLog::info("Main", "Wi-Fi connected. IP address: " + wifiManager.ipAddress());
        stateMachine.transition(DeviceState::CONNECTED);
    } else {
        ErrorLog::error("Main", "Wi-Fi connection failed within timeout. Will keep retrying in background.");
        // Stay in IDLE; wifiManager.tick() in loop() will keep retrying,
        // and we promote to CONNECTED as soon as it succeeds.
    }

    // 3) Web + WebSocket servers (only meaningful once Wi-Fi is up, but
    //    safe to start regardless — LittleFS mount doesn't depend on Wi-Fi).
    if (!webServer.begin()) {
        ErrorLog::error("Main", "Web server failed to start (LittleFS mount error).");
        stateMachine.transition(DeviceState::ERROR);
    }

    ErrorLog::info("Main", "Setup complete.");
}

void loop() {
    esp_task_wdt_reset();

    wifiManager.tick();

    // Promote IDLE -> CONNECTED as soon as Wi-Fi comes up in the background.
    if (stateMachine.current() == DeviceState::IDLE && wifiManager.isConnected()) {
        stateMachine.transition(DeviceState::CONNECTED);
    }
    // Demote back if Wi-Fi drops outside of an active typing job (typing
    // job disconnects are handled inside typing_engine.cpp / web_server.cpp
    // so an in-progress job fails safely rather than being silently
    // reclassified).
    if (!wifiManager.isConnected() &&
        (stateMachine.current() == DeviceState::CONNECTED || stateMachine.current() == DeviceState::READY)) {
        stateMachine.transition(DeviceState::IDLE);
    }

    webServer.tick();
    typingEngine.tick();

    unsigned long now = millis();
    if (now - lastStatusBroadcast >= STATUS_BROADCAST_INTERVAL_MS) {
        lastStatusBroadcast = now;
        webServer.broadcastStatus();
    }
}
