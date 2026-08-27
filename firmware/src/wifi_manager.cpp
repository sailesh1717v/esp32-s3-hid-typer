#include "wifi_manager.h"
#include "config.h"
#include <ESPmDNS.h>

WifiManager::WifiManager() : _lastReconnectAttemptMs(0), _wasConnected(false) {}

bool WifiManager::begin(const char* ssid, const char* password) {
    _ssid = ssid;
    _password = password;

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false); // lower latency for interactive control traffic
    WiFi.begin(ssid, password);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
        delay(200);
    }

    _wasConnected = (WiFi.status() == WL_CONNECTED);

    if (_wasConnected) {
        if (MDNS.begin(MDNS_HOSTNAME)) {
            MDNS.addService("http", "tcp", HTTP_PORT);
        }
    }

    return _wasConnected;
}

void WifiManager::tick() {
    bool connected = (WiFi.status() == WL_CONNECTED);

    if (!connected) {
        unsigned long now = millis();
        if (now - _lastReconnectAttemptMs >= WIFI_RECONNECT_INTERVAL_MS) {
            _lastReconnectAttemptMs = now;
            WiFi.disconnect();
            WiFi.begin(_ssid.c_str(), _password.c_str());
        }
    } else if (!_wasConnected) {
        // Just came back up after a drop; re-register mDNS.
        MDNS.begin(MDNS_HOSTNAME);
        MDNS.addService("http", "tcp", HTTP_PORT);
    }

    _wasConnected = connected;
}

bool WifiManager::isConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

String WifiManager::ipAddress() const {
    return WiFi.localIP().toString();
}

int8_t WifiManager::rssi() const {
    return WiFi.RSSI();
}
