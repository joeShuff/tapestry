#include "settings.h"
#include <Preferences.h>
#include <esp_mac.h>

// secrets.h is optional now: if it exists its Wi-Fi details are used until
// the user saves different ones in the portal.
#if __has_include("secrets.h")
#include "secrets.h"
#define HAVE_SECRETS 1
#endif

namespace {
  Preferences prefs;
  SemaphoreHandle_t lock;

  String getStr(const char* key, const char* fallback) {
    xSemaphoreTake(lock, portMAX_DELAY);
    String v = prefs.getString(key, fallback);
    xSemaphoreGive(lock);
    return v;
  }

  void putStr(const char* key, const String& value) {
    xSemaphoreTake(lock, portMAX_DELAY);
    prefs.putString(key, value);
    xSemaphoreGive(lock);
  }
}

namespace Settings {

void begin() {
  lock = xSemaphoreCreateMutex();
  prefs.begin("tapestry", false);
}

String wifiSsid() {
#ifdef HAVE_SECRETS
  return getStr("wifi_ssid", WIFI_SSID);
#else
  return getStr("wifi_ssid", "");
#endif
}

String wifiPassword() {
#ifdef HAVE_SECRETS
  return getStr("wifi_pass", WIFI_PASSWORD);
#else
  return getStr("wifi_pass", "");
#endif
}

void setWifi(const String& ssid, const String& password) {
  putStr("wifi_ssid", ssid);
  putStr("wifi_pass", password);
}

String deviceName() {
  String name = getStr("name", "");
  return name.length() ? name : "Tapestry " + shortId();
}

void setDeviceName(const String& name) {
  String n = name;
  n.trim();
  if (n.length() > 40) n = n.substring(0, 40);
  putStr("name", n);
}

AudioSource source() {
  xSemaphoreTake(lock, portMAX_DELAY);
  uint8_t v = prefs.getUChar("source", (uint8_t)AudioSource::Local);
  xSemaphoreGive(lock);
  return v == (uint8_t)AudioSource::Server ? AudioSource::Server : AudioSource::Local;
}

String serverUrl() {
  String url = getStr("server_url", "");
  while (url.endsWith("/")) url.remove(url.length() - 1);
  return url;
}

void setSource(AudioSource s, const String& url) {
  xSemaphoreTake(lock, portMAX_DELAY);
  prefs.putUChar("source", (uint8_t)s);
  prefs.putString("server_url", url);
  xSemaphoreGive(lock);
}

int startVolume() {
  xSemaphoreTake(lock, portMAX_DELAY);
  int v = prefs.getInt("start_vol", 20);
  xSemaphoreGive(lock);
  return v;
}

void setStartVolume(int percent) {
  xSemaphoreTake(lock, portMAX_DELAY);
  prefs.putInt("start_vol", constrain(percent, 0, 100));
  xSemaphoreGive(lock);
}

String deviceId() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);   // works before Wi-Fi starts
  char out[13];
  snprintf(out, sizeof(out), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return out;
}

String shortId() {
  return deviceId().substring(8);
}

}  // namespace Settings
