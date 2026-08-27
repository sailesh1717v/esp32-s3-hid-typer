#include "web_server.h"
#include "config.h"
#include "error_handling.h"
#include <LittleFS.h>

AppWebServer::AppWebServer(CommandProcessor& processor, StateMachine& state)
    : _http(HTTP_PORT), _ws(WEBSOCKET_PORT), _processor(processor), _state(state) {
    for (int i = 0; i < MAX_WS_CLIENTS; i++) _clientAuthed[i] = false;
}

static String contentTypeFor(const String& path) {
    if (path.endsWith(".html")) return "text/html";
    if (path.endsWith(".css")) return "text/css";
    if (path.endsWith(".js")) return "application/javascript";
    if (path.endsWith(".json")) return "application/json";
    if (path.endsWith(".ico")) return "image/x-icon";
    return "text/plain";
}

void AppWebServer::setupHttpRoutes() {
    // Serve any file that exists in LittleFS under its own path.
    _http.onNotFound([this]() {
        String path = _http.uri();
        if (path == "/") path = "/index.html";

        if (LittleFS.exists(path)) {
            File f = LittleFS.open(path, "r");
            _http.streamFile(f, contentTypeFor(path));
            f.close();
        } else {
            _http.send(404, "text/plain", "Not found: " + path);
        }
    });

    _http.on("/health", HTTP_GET, [this]() {
        _http.send(200, "application/json", "{\"ok\":true}");
    });
}

bool AppWebServer::begin() {
    if (!LittleFS.begin(true)) {
        ErrorLog::error("WebServer", "Failed to mount LittleFS. Did you upload the filesystem image?");
        return false;
    }

    setupHttpRoutes();
    _http.begin();

    _ws.begin();
    _ws.onEvent([this](uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
        this->onWsEvent(num, type, payload, length);
    });

    ErrorLog::info("WebServer", "HTTP on port " + String(HTTP_PORT) + ", WebSocket on port " + String(WEBSOCKET_PORT));
    return true;
}

void AppWebServer::tick() {
    _http.handleClient();
    _ws.loop();
}

void AppWebServer::onWsEvent(uint8_t clientNum, WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {
        case WStype_CONNECTED: {
            if (clientNum < MAX_WS_CLIENTS) _clientAuthed[clientNum] = false;
            ErrorLog::info("WebServer", "Client " + String(clientNum) + " connected.");
            if (_state.current() == DeviceState::CONNECTED) {
                _state.transition(DeviceState::READY);
            }
            break;
        }

        case WStype_DISCONNECTED: {
            if (clientNum < MAX_WS_CLIENTS) _clientAuthed[clientNum] = false;
            ErrorLog::info("WebServer", "Client " + String(clientNum) + " disconnected.");

            // If the disconnecting client was mid-job, fail safe: stop
            // typing rather than leaving the device silently running with
            // nobody watching.
            if (_state.current() == DeviceState::TYPING || _state.current() == DeviceState::PAUSED) {
                _state.transition(DeviceState::DISCONNECTED);
            }
            break;
        }

        case WStype_TEXT: {
            if (clientNum >= MAX_WS_CLIENTS) return;

            String msg((char*)payload, length);
            bool authed = _clientAuthed[clientNum];
            bool becameAuthed = false;

            std::vector<String> responses = _processor.processMessage(msg, authed, becameAuthed);
            if (becameAuthed) _clientAuthed[clientNum] = true;

            for (auto& r : responses) {
                _ws.sendTXT(clientNum, r);
            }

            // Give an immediate status snapshot after any successful,
            // state-changing command so the UI feels responsive instead of
            // waiting for the next periodic broadcast.
            broadcastStatus();
            break;
        }

        default:
            break;
    }
}

void AppWebServer::broadcastStatus() {
    String statusJson = _processor.buildStatusJson();
    for (uint8_t i = 0; i < MAX_WS_CLIENTS; i++) {
        if (_clientAuthed[i]) {
            _ws.sendTXT(i, statusJson);
        }
    }
}
