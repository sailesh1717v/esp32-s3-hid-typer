#include "typing_engine.h"
#include "config.h"

// ----------------------------------------------------------------------------
// UTF-8 decoding
// ----------------------------------------------------------------------------
bool decodeUtf8(const String& input, std::vector<uint32_t>& outCodepoints, size_t& badByteIndex) {
    outCodepoints.clear();
    const uint8_t* bytes = (const uint8_t*)input.c_str();
    size_t len = input.length();
    size_t i = 0;

    while (i < len) {
        uint8_t b0 = bytes[i];
        uint32_t cp = 0;
        size_t extra = 0;

        if ((b0 & 0x80) == 0x00) {           // 0xxxxxxx
            cp = b0;
            extra = 0;
        } else if ((b0 & 0xE0) == 0xC0) {     // 110xxxxx
            cp = b0 & 0x1F;
            extra = 1;
        } else if ((b0 & 0xF0) == 0xE0) {     // 1110xxxx
            cp = b0 & 0x0F;
            extra = 2;
        } else if ((b0 & 0xF8) == 0xF0) {     // 11110xxx
            cp = b0 & 0x07;
            extra = 3;
        } else {
            badByteIndex = i;
            return false; // invalid leading byte
        }

        if (i + extra >= len && extra > 0) {
            badByteIndex = i;
            return false; // truncated sequence
        }

        for (size_t k = 1; k <= extra; k++) {
            uint8_t bk = bytes[i + k];
            if ((bk & 0xC0) != 0x80) {
                badByteIndex = i;
                return false; // malformed continuation byte
            }
            cp = (cp << 6) | (bk & 0x3F);
        }

        outCodepoints.push_back(cp);
        i += (extra + 1);
    }

    return true;
}

// ----------------------------------------------------------------------------
// TypingEngine
// ----------------------------------------------------------------------------
TypingEngine::TypingEngine(HidKeyboardOutput& hid, StateMachine& state)
    : _hid(hid), _state(state), _index(0), _active(false), _paused(false),
      _startedAtMs(0), _pausedAccumMs(0), _pauseBeganAtMs(0), _nextCharDueMs(0),
      _wpm(DEFAULT_WPM) {}

ValidationResult TypingEngine::validate(const String& utf8Text) {
    ValidationResult result;
    result.ok = true;
    result.firstBadIndex = 0;

    if (utf8Text.length() == 0) {
        result.ok = false;
        result.errorMessage = "Text is empty.";
        return result;
    }

    if (utf8Text.length() > MAX_TEXT_LENGTH) {
        result.ok = false;
        result.errorMessage = "Text exceeds maximum length of " + String(MAX_TEXT_LENGTH) + " characters.";
        return result;
    }

    std::vector<uint32_t> codepoints;
    size_t badByte = 0;
    if (!decodeUtf8(utf8Text, codepoints, badByte)) {
        result.ok = false;
        result.firstBadIndex = badByte;
        result.errorMessage = "Text contains malformed UTF-8 at byte " + String((unsigned)badByte) + ".";
        return result;
    }

    for (size_t idx = 0; idx < codepoints.size(); idx++) {
        if (HidKeyboardOutput::classify(codepoints[idx]) == CharSupport::UNSUPPORTED) {
            result.ok = false;
            result.firstBadIndex = idx;
            char buf[128];
            snprintf(buf, sizeof(buf),
                     "Unsupported character (U+%04X) at position %u. Only "
                     "printable ASCII, tab, and newline are supported by a "
                     "standard US HID keyboard report.",
                     (unsigned)codepoints[idx], (unsigned)idx);
            result.errorMessage = String(buf);
            return result;
        }
    }

    return result;
}

void TypingEngine::start(const String& utf8Text, uint16_t wpm) {
    std::vector<uint32_t> codepoints;
    size_t badByte = 0;
    decodeUtf8(utf8Text, codepoints, badByte); // already validated by caller

    _codepoints = codepoints;
    _index = 0;
    _wpm = constrain(wpm, MIN_WPM, MAX_WPM);
    _active = true;
    _paused = false;
    _startedAtMs = millis();
    _pausedAccumMs = 0;
    _nextCharDueMs = millis(); // send first character immediately
}

void TypingEngine::pause() {
    if (!_active || _paused) return;
    _paused = true;
    _pauseBeganAtMs = millis();
    _hid.releaseAll();
}

void TypingEngine::resume() {
    if (!_active || !_paused) return;
    _paused = false;
    _pausedAccumMs += (millis() - _pauseBeganAtMs);
    _nextCharDueMs = millis(); // resume immediately, don't "catch up" in a burst
}

void TypingEngine::stop() {
    _active = false;
    _paused = false;
    _hid.releaseAll();
}

unsigned long TypingEngine::baseDelayMs() const {
    // Average English word length is treated as 5 characters (the
    // standard convention used for WPM calculations), so:
    //   ms per character = 60000 / (wpm * 5)
    if (_wpm == 0) return 200;
    return 60000UL / ((unsigned long)_wpm * 5UL);
}

unsigned long TypingEngine::extraDelayForLastChar() const {
    if (_index == 0) return 0;
    uint32_t prev = _codepoints[_index - 1];
    switch (prev) {
        case '.': case '!': case '?':
            return SENTENCE_PAUSE_MS;
        case ',': case ';': case ':':
            return CLAUSE_PAUSE_MS;
        case '\n':
            return PARAGRAPH_PAUSE_MS;
        default:
            return 0;
    }
}

void TypingEngine::sendCodepoint(uint32_t cp) {
    if (cp == '\n') {
        _hid.sendEnter();
    } else if (cp == '\t') {
        _hid.sendTab();
    } else {
        _hid.sendChar((char)cp);
    }
}

void TypingEngine::tick() {
    if (!_active || _paused) return;

    if (_index >= _codepoints.size()) {
        _active = false;
        _state.transition(DeviceState::COMPLETED);
        return;
    }

    unsigned long now = millis();
    if (now < _nextCharDueMs) return; // not time yet; return immediately, non-blocking

    if (!_hid.isMounted()) {
        // USB HID link lost mid-job: fail safe rather than silently
        // dropping keystrokes.
        _active = false;
        _hid.releaseAll();
        _state.transition(DeviceState::DISCONNECTED);
        return;
    }

    sendCodepoint(_codepoints[_index]);
    _index++;

    unsigned long delay = baseDelayMs() + extraDelayForLastChar();
    _nextCharDueMs = now + delay;

    if (_index >= _codepoints.size()) {
        _active = false;
        _state.transition(DeviceState::COMPLETED);
    }
}

void TypingEngine::setWpm(uint16_t wpm) {
    _wpm = constrain(wpm, MIN_WPM, MAX_WPM);
}

TypingProgress TypingEngine::progress() const {
    TypingProgress p;
    p.totalChars = _codepoints.size();
    p.typedChars = _index;
    p.percentComplete = p.totalChars == 0 ? 0.0f : (100.0f * (float)p.typedChars / (float)p.totalChars);

    unsigned long now = millis();
    unsigned long pausedMs = _pausedAccumMs + (_paused ? (now - _pauseBeganAtMs) : 0);
    p.elapsedMs = (now > _startedAtMs) ? (now - _startedAtMs - pausedMs) : 0;

    if (p.elapsedMs > 0 && p.typedChars > 0) {
        p.currentWpm = (p.typedChars / 5.0f) / ((float)p.elapsedMs / 60000.0f);
    } else {
        p.currentWpm = 0.0f;
    }

    unsigned long remainingChars = (p.totalChars > p.typedChars) ? (p.totalChars - p.typedChars) : 0;
    p.estimatedRemainingMs = remainingChars * baseDelayMs();

    return p;
}
