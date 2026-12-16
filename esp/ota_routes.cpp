// Web portal routes for over-the-air updates. Built only when the on-device
// web portal (web_portal.h, ESPAsyncWebServer) is in the sketch; the portal
// calls portalRegisterExtraRoutes() before server.begin().
//
//   GET  /api/ota            status (see otaStatusJson)
//   POST /api/ota/check      look for an update now
//   POST /api/ota/install    install the available update now
//   POST /api/ota/settings   form fields, all optional: channel=latest|edge|off,
//                            auto=0|1, manifest_url=<url or empty>
//
// Every POST from a page on another site is refused (portalForeignOrigin):
// forms and multipart uploads are "simple" requests that a browser sends
// cross-site without asking first.
//   POST /api/ota/upload     multipart: the .bin, plus the release's manifest.json
//                            (as a second file, or a text field named "manifest")

#if __has_include("web_portal.h") && __has_include(<ESPAsyncWebServer.h>)

#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "web_portal.h"
#include "ota.h"

static String uploadError;
static String uploadManifest;
static bool uploadIsManifest = false;
static bool uploadStarted = false;
static AsyncWebServerRequest* uploadRequest = nullptr;   // the request the state above belongs to

static void sendResult(AsyncWebServerRequest* req, bool ok, const String& error = "") {
  JsonDocument doc;
  doc["ok"] = ok;
  if (!ok) doc["error"] = error;
  String body;
  serializeJson(doc, body);
  req->send(ok ? 200 : 400, "application/json", body);
}

static bool refuseForeign(AsyncWebServerRequest* req) {
  if (!portalForeignOrigin(req)) return false;
  sendResult(req, false, "requests from other web sites aren't allowed");
  return true;
}

static bool flag(AsyncWebServerRequest* req, const char* name) {
  String v = req->getParam(name, true)->value();
  return v == "1" || v == "true" || v == "on";
}

void portalRegisterExtraRoutes(AsyncWebServer& server) {
  server.on("/api/ota", HTTP_GET, [](AsyncWebServerRequest* req) {
    String body;
    otaStatusJson(body);
    req->send(200, "application/json", body);
  });

  server.on("/api/ota/check", HTTP_POST, [](AsyncWebServerRequest* req) {
    if (refuseForeign(req)) return;
    sendResult(req, otaCheckNow(), "an update job is already running");
  });

  server.on("/api/ota/install", HTTP_POST, [](AsyncWebServerRequest* req) {
    if (refuseForeign(req)) return;
    sendResult(req, otaInstallAvailable(), "an update job is already running");
  });

  server.on("/api/ota/settings", HTTP_POST, [](AsyncWebServerRequest* req) {
    if (refuseForeign(req)) return;
    if (req->hasParam("channel", true)) {
      String c = req->getParam("channel", true)->value();
      if (c != "latest" && c != "edge" && c != "off") {
        sendResult(req, false, "channel must be latest, edge or off");
        return;
      }
      otaSetChannel(c);
    }
    if (req->hasParam("auto", true)) otaSetAutoInstall(flag(req, "auto"));
    if (req->hasParam("manifest_url", true)) otaSetCustomManifestUrl(req->getParam("manifest_url", true)->value());
    String body;
    otaStatusJson(body);
    req->send(200, "application/json", body);
  });

  server.on(
    "/api/ota/upload", HTTP_POST,
    [](AsyncWebServerRequest* req) {
      bool mine = req == uploadRequest;
      uploadRequest = nullptr;
      if (refuseForeign(req)) {
        if (mine) otaUploadAbort();
        return;
      }
      if (!mine || !uploadStarted) {
        if (mine) otaUploadAbort();
        sendResult(req, false, mine && uploadError.length() ? uploadError : "no firmware file in the upload");
        return;
      }
      if (uploadError.length()) {
        otaUploadAbort();
        sendResult(req, false, uploadError);
        return;
      }
      String manifest = uploadManifest;
      if (manifest.isEmpty() && req->hasParam("manifest", true)) manifest = req->getParam("manifest", true)->value();
      String err;
      bool ok = otaUploadEnd(manifest.length() ? manifest.c_str() : nullptr, err);
      sendResult(req, ok, err);   // on success the player reboots a moment later
    },
    [](AsyncWebServerRequest* req, const String& filename, size_t index, uint8_t* data, size_t len, bool final) {
      if (portalForeignOrigin(req)) return;   // not one byte goes to flash
      if (req != uploadRequest) {   // first chunk of a new request
        uploadRequest = req;
        uploadError = "";
        uploadManifest = "";
        uploadStarted = false;
        req->onDisconnect([]() { otaUploadAbort(); });
      }
      if (index == 0) {
        uploadIsManifest = filename.endsWith(".json");
        if (!uploadIsManifest && !uploadStarted) {
          uploadStarted = otaUploadBegin(0);
          if (!uploadStarted) uploadError = "an update is already running";
        }
      }
      if (uploadIsManifest) {
        if (uploadManifest.length() + len < 4096) uploadManifest.concat((const char*)data, len);
        return;
      }
      if (uploadError.isEmpty() && len && !otaUploadWrite(data, len)) uploadError = "writing the firmware failed";
    });
}

#endif
