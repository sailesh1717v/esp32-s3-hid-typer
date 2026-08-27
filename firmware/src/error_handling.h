// ============================================================================
// error_handling.h — Centralized logging / fail-safe helpers
// ============================================================================
#pragma once
#include <Arduino.h>

enum class LogLevel : uint8_t { DEBUG, INFO, WARN, ERROR };

namespace ErrorLog {
    void log(LogLevel level, const char* module, const String& message);
    inline void debug(const char* module, const String& msg) { log(LogLevel::DEBUG, module, msg); }
    inline void info(const char* module, const String& msg)  { log(LogLevel::INFO, module, msg); }
    inline void warn(const char* module, const String& msg)  { log(LogLevel::WARN, module, msg); }
    inline void error(const char* module, const String& msg) { log(LogLevel::ERROR, module, msg); }
}
