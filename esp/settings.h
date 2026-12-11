// Settings the user changes from the web portal. Stored in the ESP32's
// non-volatile storage (NVS), so they survive reboots and SD card swaps.
#pragma once
#include <Arduino.h>

enum class AudioSource : uint8_t {
  Local = 0,    // cards and audio live on this player's SD card (the default)
  Server = 1,   // cards and audio come from a Tapestry server, cached on SD
};

namespace Settings {
  void begin();

  // Wi-Fi. Empty SSID means "not set up yet": the player starts its own
  // access point so the user can enter one from the portal.
  String wifiSsid();
  String wifiPassword();
  void setWifi(const String& ssid, const String& password);

  // Friendly name shown in the portal, the app and the mDNS instance name.
  String deviceName();
  void setDeviceName(const String& name);

  AudioSource source();
  String serverUrl();                       // e.g. http://192.168.0.15:8120
  void setSource(AudioSource source, const String& serverUrl);

  // Start-up volume in percent. Kept separate from the live volume, which
  // the buttons change and deep sleep remembers.
  int startVolume();
  void setStartVolume(int percent);

  // Unique id and short suffix from the Wi-Fi MAC: "a1b2c3d4e5f6" and "e5f6".
  String deviceId();
  String shortId();
}
