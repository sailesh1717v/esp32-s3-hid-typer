// ============================================================================
// web_server.h — HTTP static file server + WebSocket command channel
//
// HTTP (port 80):   serves the web app files (index.html/style.css/app.js)
//                    from the ESP32's LittleFS flash filesystem.
// WebSocket (port 81): the control channel used by app.js — see
//                    command_parser.h for the JSON protocol.
// ============================================================================
#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include "command_parser.h"
#include "state_machine.h"

#define MAX_WS_CLIENTS 8

class AppWebServer {
public:
    AppWebServer(CommandProcessor& processor, StateMachine& state);

    // Mounts LittleFS and starts both the HTTP and WebSocket servers.
    // Returns false if LittleFS failed to mount (e.g. filesystem image was
    // never uploaded) — the caller should surface this clearly rather than
    // silently serving nothing.
    bool begin();

    // Must be called every loop() iteration.
    void tick();

    // Sends the current status JSON to every connected & authenticated
    // client. Called on an interval from main.cpp, and also immediately
    // after any state-changing command for a snappier UI.
    void broadcastStatus();

private:
    WebServer _http;
    WebSocketsServer _ws;
    CommandProcessor& _processor;
    StateMachine& _state;

    bool _clientAuthed[MAX_WS_CLIENTS];

    void setupHttpRoutes();
    void onWsEvent(uint8_t clientNum, WStype_t type, uint8_t* payload, size_t length);
};
