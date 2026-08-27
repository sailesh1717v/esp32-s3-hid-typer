// ============================================================================
// typing_engine.h — WPM-based character-by-character typing engine
//
// Owns the text buffer for the current job, converts a target WPM into
// per-character delays, applies natural punctuation/paragraph pauses, and
// is driven incrementally from the main loop() (never blocks with delay()
// for the whole text — see typing_engine.cpp for why that matters).
// ============================================================================
#pragma once

#include <Arduino.h>
#include <vector>
#include "hid_keyboard.h"
#include "state_machine.h"

struct TypingProgress {
    size_t totalChars;
    size_t typedChars;
    float percentComplete;
    float currentWpm;
    unsigned long elapsedMs;
    unsigned long estimatedRemainingMs;
};

// Result of validating a text payload before typing starts.
struct ValidationResult {
    bool ok;
    String errorMessage;      // populated when ok == false
    size_t firstBadIndex;     // UTF-8 byte offset of first unsupported char
};

class TypingEngine {
public:
    TypingEngine(HidKeyboardOutput& hid, StateMachine& state);

    // Validates text against MAX_TEXT_LENGTH and character support
    // (see hid_keyboard.h classify()). Does NOT start typing. The caller
    // (command_parser) decides what to do with a failed validation
    // (reject the whole job with an error, per project requirements: never
    // silently produce incorrect characters).
    ValidationResult validate(const String& utf8Text);

    // Loads a validated text buffer and target WPM, and transitions the
    // state machine IDLE-side state to TYPING. Must only be called when
    // state.canAcceptNewStartCommand() was true at the time the command
    // was received (checked by command_parser, not here, to keep this
    // class focused on typing mechanics).
    void start(const String& utf8Text, uint16_t wpm);

    void pause();
    void resume();
    void stop();

    // Must be called frequently (every loop() iteration). Sends at most
    // one character per call when it is time for the next character,
    // so the main loop never blocks and the WebSocket/HTTP servers stay
    // responsive.
    void tick();

    void setWpm(uint16_t wpm);
    uint16_t wpm() const { return _wpm; }

    TypingProgress progress() const;
    bool isActive() const { return _active; }

private:
    HidKeyboardOutput& _hid;
    StateMachine& _state;

    std::vector<uint32_t> _codepoints; // decoded text, one entry per character
    size_t _index;
    bool _active;
    bool _paused;
    unsigned long _startedAtMs;
    unsigned long _pausedAccumMs;
    unsigned long _pauseBeganAtMs;
    unsigned long _nextCharDueMs;

    uint16_t _wpm;

    unsigned long baseDelayMs() const;
    unsigned long extraDelayForLastChar() const;
    void sendCodepoint(uint32_t cp);
};

// Decodes a UTF-8 string into a vector of Unicode code points. Malformed
// UTF-8 sequences are reported back via 'ok=false' rather than silently
// skipped or replaced, consistent with the "never silently produce
// incorrect characters" requirement.
bool decodeUtf8(const String& input, std::vector<uint32_t>& outCodepoints, size_t& badByteIndex);
