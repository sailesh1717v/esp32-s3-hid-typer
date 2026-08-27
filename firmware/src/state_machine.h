// ============================================================================
// state_machine.h — Central device state machine
//
// This is the single source of truth for "what is the device doing right
// now". Every other module reads and (where appropriate) requests changes
// to this state rather than keeping its own parallel notion of status.
// Centralizing this is what prevents duplicate starts, conflicting
// commands, and corrupted state.
// ============================================================================
#pragma once

#include <Arduino.h>

enum class DeviceState : uint8_t {
    IDLE = 0,          // Booted, Wi-Fi not yet connected
    CONNECTED,          // Wi-Fi connected, web server running, no client yet
    READY,               // A browser client is connected via WebSocket
    TYPING,               // Actively sending HID keystrokes
    PAUSED,                // Typing started, temporarily halted by user
    COMPLETED,              // Typing finished successfully
    STOPPED,                  // Typing was cancelled by user before completion
    DISCONNECTED,               // USB HID or Wi-Fi link lost during typing
    ERROR                        // Unrecoverable-without-user-action error
};

const char* stateToString(DeviceState state);

// Encapsulates the legal transitions between states. Any transition not
// explicitly allowed here is rejected, which is what prevents duplicate
// start commands, conflicting commands, and accidental restarts.
class StateMachine {
public:
    StateMachine();

    DeviceState current() const { return _state; }

    // Attempts to move to newState. Returns true and applies the change if
    // the transition is legal; returns false (and leaves state unchanged)
    // otherwise. errorOut, if non-null, receives a human-readable reason
    // when the transition is rejected.
    bool transition(DeviceState newState, const char** errorOut = nullptr);

    // Convenience predicates used by other modules.
    bool isTypingActive() const { return _state == DeviceState::TYPING; }
    bool canAcceptNewStartCommand() const;

    unsigned long msInCurrentState() const;

private:
    DeviceState _state;
    unsigned long _stateEnteredAt;

    bool isTransitionAllowed(DeviceState from, DeviceState to) const;
};
