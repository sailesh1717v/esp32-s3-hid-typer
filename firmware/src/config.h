// ============================================================================
// config.h — Central configuration for the ESP32-S3 HID Typer firmware
//
// Edit the values in this file to match your network and preferences.
// Nothing in this file changes behavior on its own; other modules read
// these constants.
// ============================================================================
#pragma once

#include <stdint.h>

// ----------------------------------------------------------------------------
// Wi-Fi configuration
// ----------------------------------------------------------------------------
// This firmware joins your existing home/office Wi-Fi network in STATION
// mode (it does NOT create its own access point). This keeps the device on
// your private LAN rather than broadcasting a new open network.
//
// Fill these in before flashing. Do not commit real credentials to a public
// repository — treat this file as a local secrets file if you version it.
#define WIFI_SSID "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

// How long to wait for the initial Wi-Fi connection before giving up and
// retrying (milliseconds).
#define WIFI_CONNECT_TIMEOUT_MS 15000

// How long to wait between reconnect attempts after a dropped connection.
#define WIFI_RECONNECT_INTERVAL_MS 5000

// If mDNS is available, the device will also be reachable at this hostname,
// e.g. http://esp32-typer.local (mDNS support on macOS is built in via
// Bonjour, so no extra software is required).
#define MDNS_HOSTNAME "esp32-typer"

// ----------------------------------------------------------------------------
// Network server ports
// ----------------------------------------------------------------------------
#define HTTP_PORT 80
#define WEBSOCKET_PORT 81

// ----------------------------------------------------------------------------
// Security
// ----------------------------------------------------------------------------
// A simple shared-secret token the web UI must send with every command.
// This is NOT strong authentication (there is no encryption on plain
// ws:// / http://), but it stops a device that merely joins the same Wi-Fi
// network from issuing keystrokes without at least knowing this value.
// Change this before using the project. See documentation/architecture.md
// for a discussion of the security model and its limits.
#define AUTH_TOKEN "change-me-local-token"

// ----------------------------------------------------------------------------
// Typing engine defaults
// ----------------------------------------------------------------------------
#define DEFAULT_WPM 60
#define MIN_WPM 5
#define MAX_WPM 300

// Extra pause (milliseconds) inserted after sentence-ending punctuation
// (. ! ?) to mimic a natural typing cadence. This is a cosmetic timing
// feature only — it does not disguise automation or evade any detection
// system, it simply avoids a robotic constant-interval keystroke pattern
// for legitimate local automation/testing use.
#define SENTENCE_PAUSE_MS 220

// Extra pause after commas, semicolons, colons.
#define CLAUSE_PAUSE_MS 90

// Extra pause after a newline / paragraph break.
#define PARAGRAPH_PAUSE_MS 350

// ----------------------------------------------------------------------------
// Text limits
// ----------------------------------------------------------------------------
// Maximum characters accepted in a single text payload. Large texts are
// rejected outright rather than silently truncated, so the user always
// knows exactly what will be typed.
#define MAX_TEXT_LENGTH 20000

// ----------------------------------------------------------------------------
// Misc timing
// ----------------------------------------------------------------------------
#define STATUS_BROADCAST_INTERVAL_MS 200
#define COMMAND_TIMEOUT_MS 10000
#define WATCHDOG_TIMEOUT_S 30
