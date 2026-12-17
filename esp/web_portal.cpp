#include "web_portal.h"
#include "library.h"
#include "settings.h"
#include "portal_assets.h"

#include <WiFi.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <SD.h>
#include <ArduinoJson.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <mbedtls/sha256.h>

__attribute__((weak)) void portalRegisterExtraRoutes(AsyncWebServer&) {}
volatile bool portalPlaybackBlocked = false;

bool portalForeignOrigin(AsyncWebServerRequest* req) {
  if (req->method() == HTTP_GET || !req->hasHeader("Origin")) return false;   // curl and the app send none
  return req->getHeader("Origin")->value() != "http://" + req->host();
}

namespace {

AsyncWebServer server(80);
DNSServer dns;

// ---------- shared state ----------

SemaphoreHandle_t statusLock;
PlayerStatus status;
QueueHandle_t commands;

bool apMode = false;
bool mdnsStarted = false;
bool clockStarted = false;
uint32_t lastStaAttempt = 0;
uint32_t setupUntil = 0;          // set-up mode opened by the button ends at this millis(); 0 = not
bool wasConnected = false;
uint32_t restartAt = 0;           // millis() when a scheduled restart is due; 0 = none
bool mdnsRefresh = false;         // name changed: re-announce from the main loop

uint64_t sdTotalCache = 0, sdUsedCache = 0;
uint32_t sdCacheAt = 0;
bool sdCacheValid = false;

constexpr uint32_t STA_CONNECT_MS   = 15000;   // first join at boot
constexpr uint32_t STA_RETRY_MS     = 30000;   // retry the saved network this often
constexpr uint32_t SETUP_MODE_MS    = 600000;  // set-up mode opened by the button lasts 10 minutes
constexpr const char* AP_IP_URL     = "http://192.168.4.1/";

PlayerStatus readStatus() {
  xSemaphoreTake(statusLock, portMAX_DELAY);
  PlayerStatus s = status;
  xSemaphoreGive(statusLock);
  return s;
}

String hostName() {
  return "tapestry-" + Settings::shortId();
}

// ---------- network ----------

void startMdns() {
  if (mdnsStarted) MDNS.end();
  mdnsStarted = MDNS.begin(hostName().c_str());

  if (!mdnsStarted) {
    Serial.println("mDNS failed to start");
    return;
  }

  // Contract agreed with the phone app: _tapestry._tcp on port 80,
  // instance name = friendly name, TXT id/name/fw/path.
  MDNS.setInstanceName(Settings::deviceName().c_str());
  MDNS.addService("tapestry", "tcp", 80);
  MDNS.addServiceTxt("tapestry", "tcp", "id", Settings::deviceId().c_str());
  MDNS.addServiceTxt("tapestry", "tcp", "name", Settings::deviceName().c_str());
  MDNS.addServiceTxt("tapestry", "tcp", "fw", TAPESTRY_FW_VERSION);
  MDNS.addServiceTxt("tapestry", "tcp", "path", "/");
  MDNS.addService("http", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "path", "/");

  Serial.printf("mDNS: http://%s.local/\n", hostName().c_str());
}

void onJoined() {
  Serial.print("Wi-Fi connected. Portal at http://");
  Serial.print(WiFi.localIP());
  Serial.printf("/ or http://%s.local/\n", hostName().c_str());

  if (!clockStarted) {
    configTime(0, 0, "pool.ntp.org", "time.google.com");   // timestamps for the library
    clockStarted = true;
  }
  startMdns();
}

void startAccessPoint() {
  String ssid = "Tapestry-" + Settings::shortId();
  ssid.toUpperCase();
  ssid.replace("TAPESTRY", "Tapestry");

  // AP+STA so the player can scan for networks and keep retrying the saved one.
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ssid.c_str());   // open network: it only exists until Wi-Fi is set up
  dns.start(53, "*", WiFi.softAPIP());
  apMode = true;

  Serial.printf("Set-up mode: join the Wi-Fi network \"%s\" and open %s\n", ssid.c_str(), AP_IP_URL);
  startMdns();
}

void beginNetwork() {
  WiFi.persistent(false);       // credentials live in our own settings
  WiFi.setHostname(hostName().c_str());
  WiFi.setAutoReconnect(true);

  String ssid = Settings::wifiSsid();

  if (ssid.length()) {
    Serial.printf("Connecting to Wi-Fi \"%s\"...\n", ssid.c_str());
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);       // keeps uploads and the portal responsive
    WiFi.begin(ssid.c_str(), Settings::wifiPassword().c_str());

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < STA_CONNECT_MS) delay(250);

    if (WiFi.status() == WL_CONNECTED) {
      onJoined();
      wasConnected = true;
      return;
    }

    // No open set-up network once Wi-Fi is saved: after a power cut the
    // router may just be slower than the player, and an open network would
    // let anyone nearby change its settings. Keep retrying instead; holding
    // Play/Pause for 5 s opens set-up mode on purpose (Portal::startSetupMode).
    Serial.println("Could not join Wi-Fi yet; will keep trying. Hold Play/Pause for 5 s for set-up mode.");
    lastStaAttempt = millis();
    return;
  }

  Serial.println("No Wi-Fi set up yet.");
  startAccessPoint();
  lastStaAttempt = millis();
}

void closeAccessPoint() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  apMode = false;
  setupUntil = 0;
}

// Keeps the player on the saved network, and ends set-up mode when it's done.
void networkLoop() {
  bool connected = WiFi.status() == WL_CONNECTED;
  String ssid;

  if (!apMode) {
    if (connected && !wasConnected) onJoined();   // joined late, e.g. after a router restart
    wasConnected = connected;
    if (connected) return;

    // Not joined: retry the saved network now and then.
    if (millis() - lastStaAttempt < STA_RETRY_MS) return;
    ssid = Settings::wifiSsid();
    if (!ssid.length()) return;
    lastStaAttempt = millis();
    WiFi.disconnect();
    WiFi.begin(ssid.c_str(), Settings::wifiPassword().c_str());
    return;
  }

  bool held = setupUntil && (int32_t)(setupUntil - millis()) > 0;   // set-up opened by the button

  if (setupUntil && !held) {
    Serial.println("Set-up mode timed out; closing the set-up network.");
    closeAccessPoint();
    wasConnected = false;   // re-announce once joined
    return;
  }

  if (connected && !held) {
    Serial.println("Joined the saved Wi-Fi; closing the set-up network.");
    closeAccessPoint();
    onJoined();
    wasConnected = true;
    return;
  }

  // A fresh player: quietly retry the saved network (if any) when nobody
  // is using the set-up network.
  if (connected || WiFi.softAPgetStationNum() > 0) return;
  if (millis() - lastStaAttempt < STA_RETRY_MS) return;
  ssid = Settings::wifiSsid();
  if (!ssid.length()) return;
  lastStaAttempt = millis();
  WiFi.begin(ssid.c_str(), Settings::wifiPassword().c_str());
}

// ---------- HTTP helpers ----------

void sendJson(AsyncWebServerRequest* req, int code, JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  req->send(code, "application/json", out);
}

void sendError(AsyncWebServerRequest* req, int code, const String& message) {
  JsonDocument doc;
  doc["detail"] = message;   // same shape as the FastAPI server
  sendJson(req, code, doc);
}

void sendNoContent(AsyncWebServerRequest* req) {
  req->send(204);
}

// Splits "/api/v1/files/12/content" into segments after /api/v1/.
int splitPath(const String& url, String parts[], int max) {
  String path = url.substring(strlen("/api/v1/"));
  int n = 0;
  while (path.length() && n < max) {
    int slash = path.indexOf('/');
    if (slash < 0) {
      parts[n++] = path;
      break;
    }
    if (slash > 0) parts[n++] = path.substring(0, slash);
    path = path.substring(slash + 1);
  }
  return n;
}

String urlDecode(const String& s) {
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    if (s[i] == '%' && i + 2 < s.length()) {
      out += (char)strtol(s.substring(i + 1, i + 3).c_str(), nullptr, 16);
      i += 2;
    } else {
      out += s[i];
    }
  }
  return out;
}

// JSON bodies are collected into request->_tempObject (freed by the library).
void collectBody(AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
  if (total > 4096) return;   // nothing we accept is that big
  if (index == 0) {
    req->_tempObject = malloc(total + 1);
    if (!req->_tempObject) return;
  }
  if (!req->_tempObject) return;
  memcpy((uint8_t*)req->_tempObject + index, data, len);
  if (index + len == total) ((char*)req->_tempObject)[total] = 0;
}

bool readBody(AsyncWebServerRequest* req, JsonDocument& doc) {
  if (!req->_tempObject) return false;
  return !deserializeJson(doc, (const char*)req->_tempObject);
}

void refreshSdCache(bool force = false) {
  if (!force && sdCacheValid && millis() - sdCacheAt < 60000) return;
  sdTotalCache = Library::sdTotalBytes();
  sdUsedCache = Library::sdUsedBytes();
  sdCacheAt = millis();
  sdCacheValid = true;
}

bool fileInUse(uint32_t id) {
  PlayerStatus s = readStatus();
  return s.playing && s.fileId == (int32_t)id;
}

// ---------- uploads ----------
// One upload at a time, streamed straight to the SD card with a running
// SHA-256, so files of any size fit in a few KB of RAM.

struct Upload {
  AsyncWebServerRequest* owner = nullptr;
  File file;
  mbedtls_sha256_context sha;
  uint32_t size = 0;
  uint32_t lastData = 0;
  bool done = false;
  String error;
  String filename;
  String sha256;
} up;

void resetUpload(bool removeTmp) {
  if (up.file) up.file.close();
  if (up.owner) mbedtls_sha256_free(&up.sha);
  if (removeTmp) SD.remove(Library::UPLOAD_TMP);
  up.owner = nullptr;
  up.size = 0;
  up.done = false;
  up.error = "";
  up.filename = "";
  up.sha256 = "";
}

bool isUploadRoute(AsyncWebServerRequest* req) {
  String p[4];
  int n = splitPath(req->url(), p, 4);
  if (p[0] != "files") return false;
  return (n == 1 && req->method() == HTTP_POST) ||
         (n == 3 && p[2] == "content" && req->method() == HTTP_PUT);
}

void onUpload(AsyncWebServerRequest* req, const String& filename, size_t index,
              uint8_t* data, size_t len, bool final) {
  if (index == 0) {
    if (!isUploadRoute(req) || portalForeignOrigin(req)) return;

    if (up.owner && up.owner != req) {
      if (millis() - up.lastData < 30000) return;   // another upload is running; handled in onRequest
      Serial.println("Upload: dropping a stalled upload");
      resetUpload(true);
    }

    up.owner = req;
    up.filename = filename;
    up.lastData = millis();
    mbedtls_sha256_init(&up.sha);
    mbedtls_sha256_starts(&up.sha, 0);

    req->onDisconnect([req]() {
      if (up.owner == req) {
        Serial.println("Upload: client went away, discarding");
        resetUpload(true);
      }
    });

    String lower = filename;
    lower.toLowerCase();
    if (!lower.endsWith(".mp3")) {
      up.error = "The player plays MP3 files. Convert this file to MP3 and try again.";
      return;
    }

    refreshSdCache(true);
    uint64_t freeBytes = sdTotalCache > sdUsedCache ? sdTotalCache - sdUsedCache : 0;
    if (req->contentLength() + 1024 * 1024 > freeBytes) {
      up.error = "There isn't enough space left on the SD card.";
      return;
    }

    SD.remove(Library::UPLOAD_TMP);
    up.file = SD.open(Library::UPLOAD_TMP, FILE_WRITE);
    if (!up.file) {
      up.error = "Could not write to the SD card.";
      return;
    }
    Serial.printf("Upload: receiving %s (%u bytes)\n", filename.c_str(), (unsigned)req->contentLength());
  }

  if (up.owner != req || up.error.length() || !up.file) return;

  if (len) {
    if (up.file.write(data, len) != len) {
      up.error = "Writing to the SD card failed. It may be full.";
      up.file.close();
      return;
    }
    mbedtls_sha256_update(&up.sha, data, len);
    up.size += len;
    up.lastData = millis();
  }

  if (final) {
    up.file.close();
    uint8_t hash[32];
    mbedtls_sha256_finish(&up.sha, hash);
    char hex[65];
    for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", hash[i]);
    up.sha256 = hex;
    up.done = true;
    Serial.printf("Upload: done, %u bytes, sha256 %s\n", (unsigned)up.size, hex);
  }
}

// Called from the request handler once the body is in. Returns true if the
// upload belongs to this request and finished cleanly.
bool takeUpload(AsyncWebServerRequest* req, String& error) {
  if (up.owner != req) {
    error = up.owner ? "Another upload is in progress. Try again when it finishes." : "No audio file was received.";
    return false;
  }
  if (up.error.length() || !up.done) {
    error = up.error.length() ? up.error : "The upload did not finish.";
    resetUpload(true);
    return false;
  }
  if (up.size == 0) {
    error = "The file is empty.";
    resetUpload(true);
    return false;
  }
  return true;
}

// ---------- API ----------

void apiInfo(AsyncWebServerRequest* req) {
  JsonDocument doc;
  doc["id"] = Settings::deviceId();
  doc["name"] = Settings::deviceName();
  doc["fw"] = TAPESTRY_FW_VERSION;
  doc["host"] = hostName() + ".local";
  doc["ip"] = apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  doc["mode"] = Settings::source() == AudioSource::Server ? "server" : "local";
  String out;
  serializeJson(doc, out);
  AsyncWebServerResponse* res = req->beginResponse(200, "application/json", out);
  res->addHeader("Access-Control-Allow-Origin", "*");   // lets the app probe a typed-in IP
  req->send(res);
}

void apiStatus(AsyncWebServerRequest* req) {
  PlayerStatus s = readStatus();
  refreshSdCache();

  JsonDocument doc;
  doc["id"] = Settings::deviceId();
  doc["name"] = Settings::deviceName();
  doc["fw"] = TAPESTRY_FW_VERSION;
  doc["host"] = hostName() + ".local";
  doc["source"] = Settings::source() == AudioSource::Server ? "server" : "local";
  doc["server_url"] = Settings::serverUrl();

  JsonObject w = doc["wifi"].to<JsonObject>();
  w["setup_mode"] = apMode;
  w["connected"] = WiFi.status() == WL_CONNECTED;
  w["ssid"] = Settings::wifiSsid();
  w["ip"] = apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  w["rssi"] = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;

  JsonObject p = doc["player"].to<JsonObject>();
  p["playing"] = s.playing;
  p["uid"] = s.uid;
  p["title"] = s.title;
  p["file_id"] = s.fileId;
  p["volume"] = s.volume;
  p["max_volume"] = s.maxVolume;
  p["position"] = s.positionSec;
  p["duration"] = s.durationSec;

  JsonObject st = doc["storage"].to<JsonObject>();
  st["total"] = sdTotalCache;
  st["used"] = sdUsedCache;

  String uid;
  uint32_t ago;
  if (Library::lastScan(uid, ago)) {
    JsonObject ls = doc["last_scan"].to<JsonObject>();
    ls["uid"] = uid;
    ls["ago"] = ago;
  }

  sendJson(req, 200, doc);
}

void apiPlayer(AsyncWebServerRequest* req) {
  JsonDocument body;
  if (!readBody(req, body)) return sendError(req, 400, "Expected a JSON body.");

  String action = body["action"] | "";
  PortalCommand c{ PortalCmd::PlayPause, 0 };

  if (action == "play_pause") c.cmd = PortalCmd::PlayPause;
  else if (action == "volume_up") c.cmd = PortalCmd::VolumeUp;
  else if (action == "volume_down") c.cmd = PortalCmd::VolumeDown;
  else if (action == "stop") c.cmd = PortalCmd::Stop;
  else if (action == "volume") { c.cmd = PortalCmd::SetVolume; c.value = body["volume"] | 0; }
  else if (action == "play_file") {
    c.cmd = PortalCmd::PlayFile;
    c.value = body["file_id"] | -1;
    LibraryFile f;
    if (!Library::getFile(c.value, f)) return sendError(req, 404, "That audio file no longer exists.");
  }
  else return sendError(req, 400, "Unknown action.");

  if (xQueueSend(commands, &c, 0) != pdTRUE) return sendError(req, 503, "The player is busy. Try again.");
  sendNoContent(req);
}

void apiGetSettings(AsyncWebServerRequest* req) {
  JsonDocument doc;
  doc["name"] = Settings::deviceName();
  doc["wifi_ssid"] = Settings::wifiSsid();
  doc["source"] = Settings::source() == AudioSource::Server ? "server" : "local";
  doc["server_url"] = Settings::serverUrl();
  doc["start_volume"] = Settings::startVolume();
  sendJson(req, 200, doc);
}

void apiPutSettings(AsyncWebServerRequest* req) {
  JsonDocument body;
  if (!readBody(req, body)) return sendError(req, 400, "Expected a JSON body.");

  bool restart = false;

  if (body["source"].is<const char*>() || body["server_url"].is<const char*>()) {
    String src = body["source"] | (Settings::source() == AudioSource::Server ? "server" : "local");
    String url = body["server_url"] | Settings::serverUrl();
    url.trim();
    while (url.endsWith("/")) url.remove(url.length() - 1);

    if (src == "server") {
      if (!url.startsWith("http://") && !url.startsWith("https://")) {
        return sendError(req, 400, "Enter the server address, starting with http://");
      }
      Settings::setSource(AudioSource::Server, url);
    } else {
      Settings::setSource(AudioSource::Local, url);
    }
  }

  if (body["name"].is<const char*>()) {
    String name = body["name"].as<String>();
    name.trim();
    if (!name.length()) return sendError(req, 400, "Give the player a name.");
    if (name != Settings::deviceName()) {
      Settings::setDeviceName(name);
      mdnsRefresh = true;
    }
  }

  if (body["start_volume"].is<int>()) Settings::setStartVolume(body["start_volume"]);

  if (body["wifi_ssid"].is<const char*>()) {
    String ssid = body["wifi_ssid"].as<String>();
    ssid.trim();
    if (!ssid.length()) return sendError(req, 400, "Enter the Wi-Fi network name.");
    // An omitted password keeps the saved one (the portal never shows it).
    String pass = body["wifi_password"].is<const char*>() ? body["wifi_password"].as<String>() : Settings::wifiPassword();
    if (ssid != Settings::wifiSsid() || pass != Settings::wifiPassword()) {
      Settings::setWifi(ssid, pass);
      restart = true;
    }
  }

  if (restart) restartAt = millis() + 1500;   // after the response has gone out

  JsonDocument doc;
  doc["restarting"] = restart;
  sendJson(req, 200, doc);
}

void apiWifiScan(AsyncWebServerRequest* req) {
  int n = WiFi.scanComplete();
  JsonDocument doc;

  if (n == WIFI_SCAN_FAILED) {
    WiFi.scanNetworks(true);   // async; the portal polls
    doc["scanning"] = true;
  } else if (n == WIFI_SCAN_RUNNING) {
    doc["scanning"] = true;
  } else {
    doc["scanning"] = false;
    JsonArray list = doc["networks"].to<JsonArray>();
    for (int i = 0; i < n; i++) {
      String ssid = WiFi.SSID(i);
      if (!ssid.length()) continue;
      bool seen = false;
      for (JsonObject o : list) if (o["ssid"] == ssid) seen = true;
      if (seen) continue;
      JsonObject o = list.add<JsonObject>();
      o["ssid"] = ssid;
      o["rssi"] = WiFi.RSSI(i);
      o["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    }
    WiFi.scanDelete();   // the next call starts a fresh scan
  }

  sendJson(req, 200, doc);
}

void apiFiles(AsyncWebServerRequest* req, String p[], int n) {
  auto m = req->method();

  if (n == 1 && m == HTTP_GET) {
    JsonDocument doc;
    Library::filesJson(doc.to<JsonArray>());
    return sendJson(req, 200, doc);
  }

  if (n == 1 && m == HTTP_POST) {
    String error;
    if (!takeUpload(req, error)) return sendError(req, 400, error);

    String title = req->hasParam("title", true) ? req->getParam("title", true)->value() : "";
    title.trim();
    if (!title.length()) {
      title = up.filename;
      int dot = title.lastIndexOf('.');
      if (dot > 0) title = title.substring(0, dot);
    }

    LibraryFile f;
    bool ok = Library::addFile(title, up.filename, up.size, up.sha256, f, error);
    resetUpload(false);
    sdCacheValid = false;
    if (!ok) return sendError(req, 500, error);

    JsonDocument doc;
    Library::fileJson(f, doc.to<JsonObject>());
    doc["uses"] = 0;
    return sendJson(req, 201, doc);
  }

  if (n < 2) return sendError(req, 404, "Not found.");
  uint32_t id = p[1].toInt();

  if (n == 3 && p[2] == "download" && m == HTTP_GET) {
    LibraryFile f;
    if (!Library::getFile(id, f)) return sendError(req, 404, "That audio file no longer exists.");
    return req->send(SD, Library::audioPath(id), "audio/mpeg");
  }

  if (n == 3 && p[2] == "content" && m == HTTP_PUT) {
    String error;
    if (!takeUpload(req, error)) return sendError(req, 400, error);
    if (fileInUse(id)) {
      resetUpload(true);
      return sendError(req, 409, "This audio is playing. Take the card off the player first.");
    }
    LibraryFile f;
    bool ok = Library::replaceFile(id, up.filename, up.size, up.sha256, f, error);
    resetUpload(false);
    sdCacheValid = false;
    if (!ok) return sendError(req, 404, error);
    JsonDocument doc;
    Library::fileJson(f, doc.to<JsonObject>());
    return sendJson(req, 200, doc);
  }

  if (n == 2 && m == HTTP_PATCH) {
    JsonDocument body;
    if (!readBody(req, body)) return sendError(req, 400, "Expected a JSON body.");
    String title = body["title"] | "";
    title.trim();
    if (!title.length()) return sendError(req, 400, "Enter a title.");
    LibraryFile f;
    if (!Library::renameFile(id, title, f)) return sendError(req, 404, "That audio file no longer exists.");
    JsonDocument doc;
    Library::fileJson(f, doc.to<JsonObject>());
    return sendJson(req, 200, doc);
  }

  if (n == 2 && m == HTTP_DELETE) {
    if (fileInUse(id)) return sendError(req, 409, "This audio is playing. Take the card off the player first.");
    if (!Library::deleteFile(id)) return sendError(req, 404, "That audio file no longer exists.");
    sdCacheValid = false;
    return sendNoContent(req);
  }

  sendError(req, 405, "Method not allowed.");
}

void apiMappings(AsyncWebServerRequest* req, String p[], int n) {
  auto m = req->method();

  if (n == 1 && m == HTTP_GET) {
    JsonDocument doc;
    Library::mappingsJson(doc.to<JsonArray>());
    return sendJson(req, 200, doc);
  }

  if (n != 2) return sendError(req, 404, "Not found.");
  String uid = Library::normaliseUid(urlDecode(p[1]));

  if (m == HTTP_PUT) {
    JsonDocument body;
    if (!readBody(req, body)) return sendError(req, 400, "Expected a JSON body.");
    uint32_t fileId = body["file_id"] | 0;
    String label = body["label"] | "";
    label.trim();
    String error;
    if (!Library::assign(uid, fileId, label, error)) return sendError(req, 400, error);
    JsonDocument doc;
    doc["uid"] = uid;
    doc["file_id"] = fileId;
    doc["label"] = label;
    return sendJson(req, 200, doc);
  }

  if (m == HTTP_DELETE) {
    if (!Library::unassign(uid)) return sendError(req, 404, "That card isn't assigned.");
    return sendNoContent(req);
  }

  sendError(req, 405, "Method not allowed.");
}

void apiFailed(AsyncWebServerRequest* req, String p[], int n) {
  if (n == 1 && req->method() == HTTP_GET) {
    JsonDocument doc;
    Library::failedJson(doc.to<JsonArray>());
    return sendJson(req, 200, doc);
  }
  if (n == 2 && req->method() == HTTP_DELETE) {
    Library::dismissUnknown(Library::normaliseUid(urlDecode(p[1])));
    return sendNoContent(req);
  }
  sendError(req, 405, "Method not allowed.");
}

void onApi(AsyncWebServerRequest* req) {
  String p[4];
  int n = splitPath(req->url(), p, 4);
  auto m = req->method();

  if (n == 0) return sendError(req, 404, "Not found.");
  if (portalForeignOrigin(req)) return sendError(req, 403, "Requests from other web sites aren't allowed.");

  // A failed or unexpected upload must not leave the next one locked out.
  if (up.owner == req && !isUploadRoute(req)) resetUpload(true);

  if (p[0] == "info" && m == HTTP_GET) return apiInfo(req);
  if (p[0] == "status" && m == HTTP_GET) return apiStatus(req);
  if (p[0] == "player" && m == HTTP_POST) return apiPlayer(req);
  if (p[0] == "settings" && m == HTTP_GET) return apiGetSettings(req);
  if (p[0] == "settings" && m == HTTP_PUT) return apiPutSettings(req);
  if (p[0] == "wifi" && n == 2 && p[1] == "scan") return apiWifiScan(req);
  if (p[0] == "restart" && m == HTTP_POST) {
    restartAt = millis() + 1000;
    return sendNoContent(req);
  }
  if (p[0] == "files") return apiFiles(req, p, n);
  if (p[0] == "mappings") return apiMappings(req, p, n);
  if (p[0] == "failed") return apiFailed(req, p, n);

  sendError(req, 404, "Not found.");
}

void servePortal(AsyncWebServerRequest* req) {
  AsyncWebServerResponse* res = req->beginResponse(200, "text/html", PORTAL_HTML_GZ, PORTAL_HTML_GZ_LEN);
  res->addHeader("Content-Encoding", "gzip");
  res->addHeader("Cache-Control", "no-cache");
  req->send(res);
}

bool isOurHost(AsyncWebServerRequest* req) {
  String host = req->host();
  int colon = host.indexOf(':');
  if (colon >= 0) host = host.substring(0, colon);
  return host == WiFi.softAPIP().toString() || host == WiFi.localIP().toString() ||
         host.equalsIgnoreCase(hostName() + ".local");
}

void startServer() {
  server.on("/", HTTP_GET, servePortal);
  server.on("/index.html", HTTP_GET, servePortal);
  for (const PortalAsset& a : PORTAL_EXTRAS) {   // logo (also the tab icon), manifest
    server.on(a.path, HTTP_GET, [&a](AsyncWebServerRequest* req) {
      AsyncWebServerResponse* res = req->beginResponse(200, a.type, a.data, a.len);
      res->addHeader("Content-Encoding", "gzip");
      res->addHeader("Cache-Control", "max-age=86400");
      req->send(res);
    });
  }
  server.on("/api/info", HTTP_GET, apiInfo);   // short path the phone app probes
  portalRegisterExtraRoutes(server);   // e.g. /api/ota from ota_routes.cpp
  server.on("/api/v1/*", HTTP_ANY, onApi, onUpload, collectBody);

  server.onNotFound([](AsyncWebServerRequest* req) {
    // In set-up mode every unknown address goes to the portal, so phones
    // pop up the "sign in to network" sheet with our page in it.
    if (apMode && !isOurHost(req)) return req->redirect(AP_IP_URL);
    if (req->method() == HTTP_GET && !req->url().startsWith("/api/")) return req->redirect("/");
    sendError(req, 404, "Not found.");
  });

  server.begin();
}

}  // namespace

namespace Portal {

void begin() {
  statusLock = xSemaphoreCreateMutex();
  commands = xQueueCreate(8, sizeof(PortalCommand));
  beginNetwork();
  startServer();
}

void loop() {
  if (apMode) dns.processNextRequest();
  networkLoop();

  if (mdnsRefresh) {
    mdnsRefresh = false;
    startMdns();
  }

  if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
    Serial.println("Restarting to apply new settings...");
    delay(100);
    ESP.restart();
  }
}

void startSetupMode() {
  setupUntil = millis() + SETUP_MODE_MS;
  if (!setupUntil) setupUntil = 1;
  if (!apMode) startAccessPoint();   // AP+STA: an existing connection stays up
  Serial.println("Set-up mode for 10 minutes.");
}

bool wifiConnected() {
  return !apMode && WiFi.status() == WL_CONNECTED;
}

bool setupMode() {
  return apMode;
}

void publishStatus(const PlayerStatus& s) {
  xSemaphoreTake(statusLock, portMAX_DELAY);
  status = s;
  xSemaphoreGive(statusLock);
}

bool nextCommand(PortalCommand& out) {
  return xQueueReceive(commands, &out, 0) == pdTRUE;
}

}  // namespace Portal
