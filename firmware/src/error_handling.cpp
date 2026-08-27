#include "error_handling.h"

namespace ErrorLog {
    void log(LogLevel level, const char* module, const String& message) {
        const char* tag;
        switch (level) {
            case LogLevel::DEBUG: tag = "DEBUG"; break;
            case LogLevel::INFO:  tag = "INFO "; break;
            case LogLevel::WARN:  tag = "WARN "; break;
            case LogLevel::ERROR: tag = "ERROR"; break;
            default: tag = "?????"; break;
        }
        Serial.printf("[%8lu][%s][%s] %s\n", millis(), tag, module, message.c_str());
    }
}
