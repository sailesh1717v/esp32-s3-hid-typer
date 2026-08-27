// ============================================================================
// wifi_manager.h — Wi-Fi station connection with auto-reconnect
// ============================================================================
#pragma once

#include <Arduino.h>
#include <WiFi.h>

class WifiManager {
public:
    WifiManager();

    // Starts an initial connection attempt. Non-blocking beyond the
    // configured WIFI_CONNECT_TIMEOUT_MS.
    bool begin(const char* ssid, const char* password);

    // Call every loop() iteration. Detects drops and retries on an
    // interval rather than blocking, so a Wi-Fi outage never freezes
    // the typing engine or web server loop.
    void tick();

    bool isConnected() const;
    String ipAddress() const;
    int8_t rssi() const;

private:
    String _ssid;
    String _password;
    unsigned long _lastReconnectAttemptMs;
    bool _wasConnected;
};
