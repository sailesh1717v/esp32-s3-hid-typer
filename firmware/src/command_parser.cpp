#include "command_parser.h"
#include "config.h"
#include <ArduinoJson.h>

CommandProcessor::CommandProcessor(StateMachine& state, TypingEngine& engine, HidKeyboardOutput& hid)
    : _state(state), _engine(engine), _hid(hid) {}

String CommandProcessor::errorJson(const String& message) {
    JsonDocument doc;
    doc["type"] = "error";
    doc["message"] = message;
    String out;
    serializeJson(doc, out);
    return out;
}

String CommandProcessor::ackJson(const String& command) {
    JsonDocument doc;
    doc["type"] = "ack";
    doc["command"] = command;
    String out;
    serializeJson(doc, out);
    return out;
}

String CommandProcessor::buildStatusJson() const {
    JsonDocument doc;
    doc["type"] = "status";
    doc["state"] = stateToString(_state.current());
    doc["hidMounted"] = const_cast<HidKeyboardOutput&>(_hid).isMounted();

    TypingProgress p = _engine.progress();
    doc["totalChars"] = (uint32_t)p.totalChars;
    doc["typedChars"] = (uint32_t)p.typedChars;
    doc["percent"] = p.percentComplete;
    doc["wpm"] = p.currentWpm;
    doc["targetWpm"] = _engine.wpm();
    doc["elapsedMs"] = (uint32_t)p.elapsedMs;
    doc["remainingMs"] = (uint32_t)p.estimatedRemainingMs;

    String out;
    serializeJson(doc, out);
    return out;
}

std::vector<String> CommandProcessor::processMessage(const String& rawJson, bool clientIsAuthed, bool& clientBecameAuthed) {
    std::vector<String> responses;
    clientBecameAuthed = false;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, rawJson);
    if (err) {
        responses.push_back(errorJson("Malformed JSON command."));
        return responses;
    }

    const char* type = doc["type"] | "";
    if (strlen(type) == 0) {
        responses.push_back(errorJson("Missing 'type' field."));
        return responses;
    }

    // --- Authentication gate ---------------------------------------------
    if (strcmp(type, "auth") == 0) {
        const char* token = doc["token"] | "";
        if (strcmp(token, AUTH_TOKEN) == 0) {
            clientBecameAuthed = true;
            JsonDocument ok;
            ok["type"] = "auth_ok";
            String out;
            serializeJson(ok, out);
            responses.push_back(out);
        } else {
            responses.push_back(errorJson("Invalid token."));
        }
        return responses;
    }

    if (!clientIsAuthed) {
        responses.push_back(errorJson("Not authenticated. Send {\"type\":\"auth\",\"token\":...} first."));
        return responses;
    }

    // --- Ping (keepalive, no state change) --------------------------------
    if (strcmp(type, "ping") == 0) {
        JsonDocument pong;
        pong["type"] = "pong";
        String out;
        serializeJson(pong, out);
        responses.push_back(out);
        return responses;
    }

    // --- Start --------------------------------------------------------------
    if (strcmp(type, "start") == 0) {
        if (!_state.canAcceptNewStartCommand()) {
            responses.push_back(errorJson(
                "Cannot start: device is in state " + String(stateToString(_state.current())) +
                ". Stop or wait for completion first (duplicate start commands are rejected)."));
            return responses;
        }

        const char* text = doc["text"] | "";
        uint16_t wpm = doc["wpm"] | DEFAULT_WPM;

        ValidationResult validation = _engine.validate(String(text));
        if (!validation.ok) {
            responses.push_back(errorJson(validation.errorMessage));
            return responses;
        }

        const char* transitionErr = nullptr;
        if (!_state.transition(DeviceState::TYPING, &transitionErr)) {
            responses.push_back(errorJson(String("State error: ") + transitionErr));
            return responses;
        }

        _engine.start(String(text), wpm);
        responses.push_back(ackJson("start"));
        return responses;
    }

    // --- Pause ----------------------------------------------------------------
    if (strcmp(type, "pause") == 0) {
        if (_state.current() != DeviceState::TYPING) {
            responses.push_back(errorJson("Cannot pause: not currently typing."));
            return responses;
        }
        const char* transitionErr = nullptr;
        if (!_state.transition(DeviceState::PAUSED, &transitionErr)) {
            responses.push_back(errorJson(String("State error: ") + transitionErr));
            return responses;
        }
        _engine.pause();
        responses.push_back(ackJson("pause"));
        return responses;
    }

    // --- Resume -----------------------------------------------------------------
    if (strcmp(type, "resume") == 0) {
        if (_state.current() != DeviceState::PAUSED) {
            responses.push_back(errorJson("Cannot resume: not currently paused."));
            return responses;
        }
        const char* transitionErr = nullptr;
        if (!_state.transition(DeviceState::TYPING, &transitionErr)) {
            responses.push_back(errorJson(String("State error: ") + transitionErr));
            return responses;
        }
        _engine.resume();
        responses.push_back(ackJson("resume"));
        return responses;
    }

    // --- Stop ---------------------------------------------------------------------
    if (strcmp(type, "stop") == 0) {
        if (_state.current() != DeviceState::TYPING && _state.current() != DeviceState::PAUSED) {
            responses.push_back(errorJson("Nothing to stop: device is not typing or paused."));
            return responses;
        }
        _engine.stop();
        const char* transitionErr = nullptr;
        _state.transition(DeviceState::STOPPED, &transitionErr);
        responses.push_back(ackJson("stop"));
        return responses;
    }

    // --- Acknowledge completion / stop and return to READY ------------------------
    if (strcmp(type, "reset") == 0) {
        if (_state.current() == DeviceState::COMPLETED || _state.current() == DeviceState::STOPPED) {
            _state.transition(DeviceState::READY);
            responses.push_back(ackJson("reset"));
        } else {
            responses.push_back(errorJson("Reset only valid after COMPLETED or STOPPED."));
        }
        return responses;
    }

    // --- Live WPM change ------------------------------------------------------------
    if (strcmp(type, "set_wpm") == 0) {
        uint16_t wpm = doc["wpm"] | DEFAULT_WPM;
        if (wpm < MIN_WPM || wpm > MAX_WPM) {
            responses.push_back(errorJson("wpm out of range (" + String(MIN_WPM) + "-" + String(MAX_WPM) + ")."));
            return responses;
        }
        _engine.setWpm(wpm);
        responses.push_back(ackJson("set_wpm"));
        return responses;
    }

    responses.push_back(errorJson("Unknown command type: " + String(type)));
    return responses;
}
