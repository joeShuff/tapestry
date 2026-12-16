// The player's own web portal: Wi-Fi (with a set-up access point when there
// is no network), the HTTP server and its JSON API, and mDNS so the phone
// app and browsers can find the player as tapestry-xxxx.local.
#pragma once
#include <Arduino.h>

// CI passes -DTAPESTRY_FW_VERSION="2026.12.10_1" (date-based versions).
#ifndef TAPESTRY_FW_VERSION
#define TAPESTRY_FW_VERSION "dev"
#endif

// What the main loop is doing, shown in the portal. Published by the main
// loop; the web server only reads a copy.
struct PlayerStatus {
  bool playing = false;
  char uid[32] = "";        // card whose audio is loaded
  char title[96] = "";
  int32_t fileId = -1;      // local library id, or -1 (nothing, or server audio)
  int volume = 0;
  int maxVolume = 100;
  uint32_t positionSec = 0;
  uint32_t durationSec = 0;
};

enum class PortalCmd : uint8_t { PlayPause, VolumeUp, VolumeDown, SetVolume, Stop, PlayFile };

struct PortalCommand {
  PortalCmd cmd;
  int32_t value;   // volume for SetVolume, file id for PlayFile
};

class AsyncWebServer;

// Other modules (OTA) add their own routes by defining this function in
// their own .cpp file. It runs before the server starts; the default does nothing.
void portalRegisterExtraRoutes(AsyncWebServer& server);

// True for a request that changes something and comes from another web site
// (its Origin header names a different host). Refuse those, so a page open
// on a phone on the same Wi-Fi can't drive the player.
class AsyncWebServerRequest;
bool portalForeignOrigin(AsyncWebServerRequest* req);

// Set by other modules to stop cards and the portal from starting playback
// (true while a firmware update is being written).
extern volatile bool portalPlaybackBlocked;

namespace Portal {
  // Joins the saved Wi-Fi (or starts the set-up access point) and starts the
  // web server and mDNS. Call once, after Settings::begin() and Library::begin().
  void begin();

  // Call every main loop pass: retries Wi-Fi, handles scheduled restarts.
  void loop();

  // Opens the set-up network for 10 minutes (Play/Pause held 5 s). A player
  // with no saved Wi-Fi is in set-up mode from boot.
  void startSetupMode();

  bool wifiConnected();     // joined the home network (not set-up AP mode)
  bool setupMode();         // running the set-up access point

  void publishStatus(const PlayerStatus& status);
  bool nextCommand(PortalCommand& out);   // drain from the main loop
}
