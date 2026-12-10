#include "ota.h"
#include "ota_util.h"
#include "ota_pubkey.h"

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include <mbedtls/sha256.h>
#include <mbedtls/pk.h>
#include <mbedtls/base64.h>

// ==========================================
// SETTINGS
// ==========================================

constexpr uint32_t FIRST_CHECK_DELAY_MS = 60UL * 1000;          // after boot
constexpr uint32_t CHECK_INTERVAL_MS    = 24UL * 60 * 60 * 1000;
constexpr uint32_t RETRY_INTERVAL_MS    = 60UL * 60 * 1000;      // after a failed check
constexpr uint32_t IDLE_BEFORE_INSTALL  = 2UL * 60 * 1000;       // no card, nothing playing
constexpr uint32_t HEALTHY_AFTER_MS     = 30UL * 1000;           // loop() running this long = good
constexpr uint64_t ROLLBACK_DEADLINE_US = 3ULL * 60 * 1000 * 1000;

// The web portal (when it's built in) stops playback and ignores cards while
// this is true. Weak so this file also builds without the portal.
extern volatile bool portalPlaybackBlocked __attribute__((weak));

// ==========================================
// STATE
// ==========================================

struct Available {
  String version, channel, url, sha256, sig;
  size_t size = 0;
};

static Preferences prefs;
static SemaphoreHandle_t lock;          // guards the Strings below
static volatile OtaState state = OTA_IDLE;
static volatile int progress = 0;
static volatile bool writing = false;
static volatile bool jobRunning = false;
static Available available;             // empty version = nothing newer
static String lastError;
static String rolledBack;               // version that failed to boot, if any
static String badVersion;               // never auto-install this one again

static bool pendingVerify = false;
static esp_timer_handle_t rollbackTimer = nullptr;
static esp_timer_handle_t rebootTimer = nullptr;
static uint32_t nextCheckAt = FIRST_CHECK_DELAY_MS;
static uint32_t lastBusyAt = 0;

// Upload state
static mbedtls_sha256_context uploadSha;
static size_t uploadWritten = 0;
static bool uploadActive = false;

static void setError(const String& e) {
  Serial.print("OTA: ");
  Serial.println(e);
  xSemaphoreTake(lock, portMAX_DELAY);
  lastError = e;
  xSemaphoreGive(lock);
  state = OTA_FAILED;
}

static void blockPlayback(bool on) {
  writing = on;
  if (&portalPlaybackBlocked) portalPlaybackBlocked = on;
}

// ==========================================
// ROLLBACK
// ==========================================
//
// The core's bootloader has app rollback on: a freshly installed image boots
// as "pending verify", and if it resets before it is marked valid the
// bootloader goes back to the previous one. The core would mark it valid
// straight away; returning true here tells it we'll do that ourselves, once
// loop() has been running for HEALTHY_AFTER_MS. A timer covers hangs: if the
// new image hasn't proved itself in ROLLBACK_DEADLINE_US, roll back anyway.
//
// This runs from initArduino(), before setup(), so a hang in setup() is
// covered too.

static void rollbackNow(void*) {
  Serial.println("OTA: new firmware didn't become healthy in time, rolling back");
  esp_ota_mark_app_invalid_rollback_and_reboot();
}

static void rebootNow(void*) {
  esp_restart();
}

// Reboot from a timer, so the web portal can still answer the request first.
static void scheduleReboot() {
  if (!rebootTimer) {
    esp_timer_create_args_t args = {};
    args.callback = rebootNow;
    args.name = "ota_reboot";
    esp_timer_create(&args, &rebootTimer);
  }
  esp_timer_start_once(rebootTimer, 1500 * 1000);
}

extern "C" bool verifyRollbackLater() {
  esp_ota_img_states_t s;
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (running && esp_ota_get_state_partition(running, &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) {
    pendingVerify = true;
    esp_timer_create_args_t args = {};
    args.callback = rollbackNow;
    args.name = "ota_rollback";
    if (esp_timer_create(&args, &rollbackTimer) == ESP_OK) {
      esp_timer_start_once(rollbackTimer, ROLLBACK_DEADLINE_US);
    }
  }
  return true;
}

static void markHealthy() {
  if (!pendingVerify) return;
  pendingVerify = false;
  if (rollbackTimer) esp_timer_stop(rollbackTimer);
  esp_ota_mark_app_valid_cancel_rollback();
  prefs.remove("pending");
  Serial.println("OTA: new firmware marked good");
}

// ==========================================
// SETTINGS
// ==========================================

const char* otaVersion() { return TAPESTRY_FW_VERSION; }
bool otaBusy() { return writing; }
int otaCompareVersions(const char* a, const char* b) { return otaCompareVersionsImpl(a, b); }

// Read once in otaSetup(); loop() checks these every pass, so no NVS reads there.
static String channel = "latest";
static String customUrl;
static bool autoInstall = true;
static bool allowUnsigned = false;

static void forgetAvailable() {
  xSemaphoreTake(lock, portMAX_DELAY);
  available = Available();
  xSemaphoreGive(lock);
  if (state == OTA_FAILED) state = OTA_IDLE;
  nextCheckAt = millis() + 5000;
}

String otaChannel() { return channel; }
bool otaAutoInstall() { return autoInstall; }
bool otaAllowUnsigned() { return allowUnsigned; }
void otaSetAutoInstall(bool on) { autoInstall = on; prefs.putBool("auto", on); }
void otaSetAllowUnsigned(bool on) { allowUnsigned = on; prefs.putBool("unsigned", on); }

void otaSetCustomManifestUrl(const String& url) {
  customUrl = url;
  prefs.putString("url", url);
  forgetAvailable();
}

void otaSetChannel(const String& c) {
  if (c != "latest" && c != "edge" && c != "off") return;
  channel = c;
  prefs.putString("channel", c);
  forgetAvailable();
}

String otaManifestUrl() {
  if (customUrl.length()) return customUrl;
  return channel == "edge" ? OTA_MANIFEST_EDGE : OTA_MANIFEST_LATEST;
}

// ==========================================
// SIGNATURES
// ==========================================

static String toHex(const uint8_t* b, size_t n) {
  static const char* digits = "0123456789abcdef";
  String s;
  s.reserve(n * 2);
  for (size_t i = 0; i < n; i++) {
    s += digits[b[i] >> 4];
    s += digits[b[i] & 15];
  }
  return s;
}

static bool haveKey() { return OTA_PUBLIC_KEY_PEM[0] != '\0'; }

// Checks the release signature over version, channel, size and hash.
static bool verifySignature(const Available& m, String& err) {
  if (!haveKey()) {
    Serial.println("OTA: no signing key built in, skipping signature check");
    return true;
  }
  if (m.sig.isEmpty()) {
    err = "update is not signed";
    return false;
  }

  char msg[200];
  otaSignedMessage(msg, sizeof(msg), m.version.c_str(), m.channel.c_str(),
                   (unsigned long)m.size, m.sha256.c_str());
  uint8_t digest[32];
  mbedtls_sha256((const uint8_t*)msg, strlen(msg), digest, 0);

  uint8_t sig[160];
  size_t sigLen = 0;
  if (mbedtls_base64_decode(sig, sizeof(sig), &sigLen, (const uint8_t*)m.sig.c_str(), m.sig.length()) != 0) {
    err = "signature is not valid base64";
    return false;
  }

  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int rc = mbedtls_pk_parse_public_key(&pk, (const uint8_t*)OTA_PUBLIC_KEY_PEM, sizeof(OTA_PUBLIC_KEY_PEM));
  if (rc == 0) rc = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, digest, sizeof(digest), sig, sigLen);
  mbedtls_pk_free(&pk);

  if (rc != 0) {
    err = "signature check failed";
    return false;
  }
  return true;
}

static bool parseManifest(const String& json, Available& m, String& err) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) {
    err = "manifest is not valid JSON";
    return false;
  }
  m.version = doc["version"] | "";
  m.channel = doc["channel"] | "";
  m.url = doc["url"] | "";
  m.sha256 = doc["sha256"] | "";
  m.sig = doc["sig"] | "";
  m.size = doc["size"] | 0;
  m.sha256.toLowerCase();
  if (m.version.isEmpty() || m.sha256.length() != 64) {
    err = "manifest is missing version or sha256";
    return false;
  }
  return true;
}

// ==========================================
// HTTP
// ==========================================

// Signatures carry the trust, so TLS here only needs to connect: GitHub's
// release downloads redirect across hosts whose CAs change over time, and a
// pinned bundle would eventually brick updates. A tampered image fails the
// SHA-256 and signature checks and is never booted.
static bool httpGet(HTTPClient& http, WiFiClientSecure& tls, WiFiClient& plain, const String& url) {
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setTimeout(20000);
  http.setUserAgent("tapestry-player/" TAPESTRY_FW_VERSION);
  bool ok;
  if (url.startsWith("https://")) {
    tls.setInsecure();
    ok = http.begin(tls, url);
  } else {
    ok = http.begin(plain, url);
  }
  if (!ok) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("OTA: GET %s -> %d\n", url.c_str(), code);
    http.end();
    return false;
  }
  return true;
}

static bool fetchManifest(Available& m, String& err) {
  HTTPClient http;
  WiFiClientSecure tls;
  WiFiClient plain;
  String url = otaManifestUrl();
  if (!httpGet(http, tls, plain, url)) {
    err = "couldn't download " + url;
    return false;
  }
  String body = http.getString();
  http.end();
  return parseManifest(body, m, err);
}

// ==========================================
// INSTALL
// ==========================================

static bool downloadAndInstall(const Available& m) {
  String err;
  HTTPClient http;
  WiFiClientSecure tls;
  WiFiClient plain;

  state = OTA_DOWNLOADING;
  progress = 0;
  if (!httpGet(http, tls, plain, m.url)) {
    setError("couldn't download " + m.url);
    return false;
  }

  int len = http.getSize();
  size_t total = m.size ? m.size : (len > 0 ? len : 0);
  if (len > 0 && m.size && (size_t)len != m.size) {
    http.end();
    setError("download size doesn't match the manifest");
    return false;
  }

  blockPlayback(true);
  if (!Update.begin(total ? total : UPDATE_SIZE_UNKNOWN, U_FLASH)) {
    http.end();
    blockPlayback(false);
    setError(String("can't start update: ") + Update.errorString());
    return false;
  }

  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);

  auto* stream = http.getStreamPtr();
  static uint8_t buf[4096];
  size_t written = 0;
  uint32_t lastData = millis();
  while (http.connected() && (total == 0 || written < total)) {
    size_t avail = stream->available();
    if (!avail) {
      if (millis() - lastData > 30000) break;
      delay(5);
      continue;
    }
    int n = stream->readBytes(buf, avail > sizeof(buf) ? sizeof(buf) : avail);
    if (n <= 0) continue;
    lastData = millis();
    mbedtls_sha256_update(&sha, buf, n);
    if (Update.write(buf, n) != (size_t)n) break;
    written += n;
    if (total) progress = written * 100 / total;
  }
  http.end();

  uint8_t digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);

  state = OTA_VERIFYING;
  if (total && written != total) {
    err = "download stopped early";
  } else if (toHex(digest, 32) != m.sha256) {
    err = "SHA-256 doesn't match the manifest";
    badVersion = m.version;   // don't keep downloading a broken release
  } else if (!verifySignature(m, err)) {
    badVersion = m.version;
  } else {
    if (Update.end(true)) {
      prefs.putString("pending", m.version);
      Serial.printf("OTA: installed %s, rebooting\n", m.version.c_str());
      state = OTA_REBOOTING;
      progress = 100;
      scheduleReboot();
      return true;
    }
    err = String("couldn't finish update: ") + Update.errorString();
  }

  Update.abort();
  blockPlayback(false);
  setError(err);
  return false;
}

// ==========================================
// BACKGROUND JOB
// ==========================================

enum Job : uint8_t { JOB_CHECK, JOB_INSTALL };

static void jobTask(void* arg) {
  Job job = (Job)(uintptr_t)arg;

  if (WiFi.status() != WL_CONNECTED) {
    setError("no Wi-Fi");
  } else if (job == JOB_CHECK) {
    state = OTA_CHECKING;
    Available m;
    String err;
    if (!fetchManifest(m, err)) {
      setError(err);
      nextCheckAt = millis() + RETRY_INTERVAL_MS;
    } else {
      bool newer = otaCompareVersions(m.version.c_str(), otaVersion()) > 0;
      // A manifest for another channel could be a replayed one; ignore it.
      if (customUrl.isEmpty() && m.channel != channel) newer = false;
      xSemaphoreTake(lock, portMAX_DELAY);
      available = newer ? m : Available();
      lastError = "";
      xSemaphoreGive(lock);
      Serial.printf("OTA: running %s, %s has %s%s\n", otaVersion(), otaChannel().c_str(),
                    m.version.c_str(), newer ? " (newer)" : "");
      state = OTA_IDLE;
      nextCheckAt = millis() + CHECK_INTERVAL_MS;
    }
  } else {
    xSemaphoreTake(lock, portMAX_DELAY);
    Available m = available;
    xSemaphoreGive(lock);
    if (m.version.isEmpty()) setError("no update available");
    else if (!downloadAndInstall(m)) nextCheckAt = millis() + RETRY_INTERVAL_MS;
  }

  jobRunning = false;
  vTaskDelete(nullptr);
}

static bool startJob(Job job) {
  if (jobRunning || uploadActive) return false;
  jobRunning = true;
  if (xTaskCreatePinnedToCore(jobTask, "ota", 12288, (void*)(uintptr_t)job, 1, nullptr, 0) != pdPASS) {
    jobRunning = false;
    return false;
  }
  return true;
}

bool otaCheckNow() { return startJob(JOB_CHECK); }
bool otaInstallAvailable() { return startJob(JOB_INSTALL); }

// ==========================================
// SKETCH HOOKS
// ==========================================

void otaSetup() {
  lock = xSemaphoreCreateMutex();
  prefs.begin("ota", false);
  channel = prefs.getString("channel", "latest");
  customUrl = prefs.getString("url", "");
  autoInstall = prefs.getBool("auto", true);
  allowUnsigned = prefs.getBool("unsigned", false);

  // An image we installed that isn't the one running now never became
  // healthy: remember it so we don't keep installing it.
  badVersion = prefs.getString("bad", "");
  String pending = prefs.getString("pending", "");
  if (pending.length() && pending != otaVersion() && !pendingVerify) {
    rolledBack = pending;
    badVersion = pending;
    prefs.putString("bad", pending);
    prefs.remove("pending");
    Serial.printf("OTA: %s failed to start and was rolled back\n", pending.c_str());
  }

  Serial.printf("OTA: firmware %s, channel %s%s\n", otaVersion(), otaChannel().c_str(),
                pendingVerify ? " (new, waiting to confirm it's healthy)" : "");
}

void otaLoop(bool idle) {
  uint32_t now = millis();
  if (pendingVerify && now > HEALTHY_AFTER_MS) markHealthy();
  if (!idle || writing) lastBusyAt = now;

  if (jobRunning || uploadActive || channel == "off") return;
  if (WiFi.status() != WL_CONNECTED) return;

  if ((int32_t)(now - nextCheckAt) >= 0) {
    nextCheckAt = now + CHECK_INTERVAL_MS;
    otaCheckNow();
    return;
  }

  // Install automatically only when it's safe and wanted: a newer release
  // is known, the player has been idle for a while, this isn't a developer
  // build, and that version didn't already fail to boot here.
  xSemaphoreTake(lock, portMAX_DELAY);
  String ver = available.version;
  xSemaphoreGive(lock);
  if (ver.isEmpty() || !otaAutoInstall() || state == OTA_FAILED) return;
  if (strcmp(otaVersion(), "dev") == 0 || ver == badVersion) return;
  if (now - lastBusyAt < IDLE_BEFORE_INSTALL) return;

  otaInstallAvailable();
}

void otaStatusJson(String& out) {
  static const char* names[] = { "idle", "checking", "downloading", "verifying", "rebooting", "failed" };
  JsonDocument doc;
  doc["current"] = otaVersion();
  doc["channel"] = otaChannel();
  doc["auto"] = otaAutoInstall();
  doc["allow_unsigned"] = otaAllowUnsigned();
  doc["signed_only"] = haveKey();
  doc["manifest"] = otaManifestUrl();
  doc["state"] = names[state];
  doc["progress"] = progress;
  xSemaphoreTake(lock, portMAX_DELAY);
  doc["available"] = !available.version.isEmpty();
  doc["latest"] = available.version;
  doc["error"] = lastError;
  doc["rolled_back"] = rolledBack;
  xSemaphoreGive(lock);
  serializeJson(doc, out);
}

// ==========================================
// UPLOAD FROM THE PORTAL
// ==========================================

bool otaUploadBegin(size_t size) {
  if (jobRunning || uploadActive) return false;
  if (!Update.begin(size ? size : UPDATE_SIZE_UNKNOWN, U_FLASH)) {
    setError(String("can't start update: ") + Update.errorString());
    return false;
  }
  mbedtls_sha256_init(&uploadSha);
  mbedtls_sha256_starts(&uploadSha, 0);
  uploadWritten = 0;
  uploadActive = true;
  blockPlayback(true);
  state = OTA_DOWNLOADING;
  progress = 0;
  return true;
}

bool otaUploadWrite(const uint8_t* data, size_t len) {
  if (!uploadActive) return false;
  mbedtls_sha256_update(&uploadSha, data, len);
  if (Update.write(const_cast<uint8_t*>(data), len) != len) {
    otaUploadAbort();
    setError(String("write failed: ") + Update.errorString());
    return false;
  }
  uploadWritten += len;
  return true;
}

void otaUploadAbort() {
  if (!uploadActive) return;
  mbedtls_sha256_free(&uploadSha);
  Update.abort();
  uploadActive = false;
  blockPlayback(false);
  state = OTA_IDLE;
}

bool otaUploadEnd(const char* manifestJson, String& error) {
  if (!uploadActive) {
    error = "no upload in progress";
    return false;
  }
  uint8_t digest[32];
  mbedtls_sha256_finish(&uploadSha, digest);
  String hex = toHex(digest, 32);
  state = OTA_VERIFYING;

  bool ok;
  if (manifestJson && *manifestJson) {
    Available m;
    ok = parseManifest(manifestJson, m, error);
    if (ok && m.sha256 != hex) { error = "file doesn't match the manifest"; ok = false; }
    if (ok && m.size && m.size != uploadWritten) { error = "file size doesn't match the manifest"; ok = false; }
    if (ok) ok = verifySignature(m, error);
  } else if (!haveKey() || otaAllowUnsigned()) {
    Serial.println("OTA: installing an unsigned upload");
    ok = true;
  } else {
    error = "unsigned firmware: add the release's manifest.json, or allow unsigned uploads";
    ok = false;
  }

  if (ok && !Update.end(true)) {
    error = String("couldn't finish update: ") + Update.errorString();
    ok = false;
  }
  if (!ok) {
    Update.abort();
    uploadActive = false;
    blockPlayback(false);
    setError(error);
    return false;
  }

  uploadActive = false;
  state = OTA_REBOOTING;
  progress = 100;
  Serial.printf("OTA: uploaded image installed (sha256 %s), rebooting\n", hex.c_str());
  scheduleReboot();
  return true;
}
