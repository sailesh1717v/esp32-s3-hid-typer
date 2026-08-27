#include "state_machine.h"

const char* stateToString(DeviceState state) {
    switch (state) {
        case DeviceState::IDLE: return "IDLE";
        case DeviceState::CONNECTED: return "CONNECTED";
        case DeviceState::READY: return "READY";
        case DeviceState::TYPING: return "TYPING";
        case DeviceState::PAUSED: return "PAUSED";
        case DeviceState::COMPLETED: return "COMPLETED";
        case DeviceState::STOPPED: return "STOPPED";
        case DeviceState::DISCONNECTED: return "DISCONNECTED";
        case DeviceState::ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

StateMachine::StateMachine() : _state(DeviceState::IDLE), _stateEnteredAt(millis()) {}

bool StateMachine::isTransitionAllowed(DeviceState from, DeviceState to) const {
    // ERROR is reachable from any state (fail-safe escape hatch), and IDLE
    // is reachable from ERROR/DISCONNECTED/STOPPED/COMPLETED as a reset.
    if (to == DeviceState::ERROR) return true;

    switch (from) {
        case DeviceState::IDLE:
            return to == DeviceState::CONNECTED;

        case DeviceState::CONNECTED:
            return to == DeviceState::READY || to == DeviceState::IDLE;

        case DeviceState::READY:
            return to == DeviceState::TYPING ||
                   to == DeviceState::CONNECTED ||   // client disconnected
                   to == DeviceState::IDLE;

        case DeviceState::TYPING:
            return to == DeviceState::PAUSED ||
                   to == DeviceState::COMPLETED ||
                   to == DeviceState::STOPPED ||
                   to == DeviceState::DISCONNECTED;

        case DeviceState::PAUSED:
            return to == DeviceState::TYPING ||
                   to == DeviceState::STOPPED ||
                   to == DeviceState::DISCONNECTED;

        case DeviceState::COMPLETED:
            return to == DeviceState::READY || to == DeviceState::CONNECTED;

        case DeviceState::STOPPED:
            return to == DeviceState::READY || to == DeviceState::CONNECTED;

        case DeviceState::DISCONNECTED:
            return to == DeviceState::CONNECTED || to == DeviceState::IDLE;

        case DeviceState::ERROR:
            return to == DeviceState::IDLE; // explicit recovery only

        default:
            return false;
    }
}

bool StateMachine::transition(DeviceState newState, const char** errorOut) {
    if (_state == newState) {
        // Treat re-entering the same state as a harmless no-op rather than
        // an error, EXCEPT for TYPING, where a duplicate "start" must be
        // rejected explicitly by the caller (command_parser handles that
        // using canAcceptNewStartCommand() before it ever gets here).
        return true;
    }

    if (!isTransitionAllowed(_state, newState)) {
        if (errorOut) {
            static char buf[96];
            snprintf(buf, sizeof(buf), "Illegal transition: %s -> %s",
                     stateToString(_state), stateToString(newState));
            *errorOut = buf;
        }
        return false;
    }

    _state = newState;
    _stateEnteredAt = millis();
    return true;
}

bool StateMachine::canAcceptNewStartCommand() const {
    // Only READY (a fresh connection) or COMPLETED/STOPPED (finished runs
    // that have been acknowledged and returned to READY by the server
    // logic) may accept a new "start". TYPING/PAUSED must reject to avoid
    // duplicate/conflicting starts.
    return _state == DeviceState::READY;
}

unsigned long StateMachine::msInCurrentState() const {
    return millis() - _stateEnteredAt;
}
