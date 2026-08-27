// ============================================================================
// command_parser.h — JSON WebSocket command protocol
//
// Wire protocol (all messages are single-line JSON text frames):
//
// Client -> Device:
//   {"type":"auth",    "token":"..."}
//   {"type":"start",   "text":"...", "wpm":60}
//   {"type":"pause"}
//   {"type":"resume"}
//   {"type":"stop"}
//   {"type":"set_wpm", "wpm":80}
//   {"type":"ping"}
//
// Device -> Client:
//   {"type":"status", "state":"TYPING", "totalChars":N, "typedChars":N,
//    "percent":F, "wpm":F, "elapsedMs":N, "remainingMs":N,
//    "hidMounted":bool, "wifiRssi":N}
//   {"type":"ack",     "command":"start"}
//   {"type":"error",   "message":"..."}
//   {"type":"auth_ok"}
//
// This module owns command VALIDATION and DISPATCH. It does not touch the
// network layer directly -- web_server.cpp calls processMessage() with raw
// text received from a WebSocket client, and receives back zero or more
// JSON strings to send back to that client (and separately triggers a
// status broadcast to all clients after any state-changing command).
// ============================================================================
#pragma once

#include <Arduino.h>
#include <vector>
#include "state_machine.h"
#include "typing_engine.h"
#include "hid_keyboard.h"

class CommandProcessor {
public:
    CommandProcessor(StateMachine& state, TypingEngine& engine, HidKeyboardOutput& hid);

    // Processes one raw JSON text frame from a specific client. authedClient
    // indicates whether this connection has already sent a valid "auth"
    // command. Returns the JSON response(s) to send back to the SAME
    // client that sent the message (usually exactly one).
    //
    // clientBecameAuthed is set to true if this call was the "auth" message
    // and it succeeded, so the caller (web_server) can update its per-
    // client authed flag.
    std::vector<String> processMessage(const String& rawJson, bool clientIsAuthed, bool& clientBecameAuthed);

    // Builds the current status JSON, used both for the periodic broadcast
    // and as an immediate reply after state-changing commands.
    String buildStatusJson() const;

private:
    StateMachine& _state;
    TypingEngine& _engine;
    HidKeyboardOutput& _hid;

    static String errorJson(const String& message);
    static String ackJson(const String& command);
};
