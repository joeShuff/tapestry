#include "library.h"
#include <SD.h>
#include <time.h>
#include <vector>
#include <algorithm>

namespace {

struct Card {
  String uid;
  uint32_t fileId;
  String label;
  uint32_t updated;
};

struct Unknown {
  String uid;
  uint32_t count;
  uint32_t firstMs;
  uint32_t lastMs;
  uint32_t firstSeen;   // unix time or 0
  uint32_t lastSeen;
};

constexpr const char* LIBRARY_JSON = "/tapestry/library.json";
constexpr const char* LIBRARY_TMP  = "/tapestry/library.json.tmp";
constexpr const char* AUDIO_DIR    = "/tapestry/audio";
constexpr size_t MAX_UNKNOWN = 20;

std::vector<LibraryFile> files;
std::vector<Card> cards;
std::vector<Unknown> unknown;
uint32_t nextId = 1;
String lastScanUid;
uint32_t lastScanMs = 0;
SemaphoreHandle_t lock;

struct Guard {
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};

uint32_t now() {
  time_t t = time(nullptr);
  return t > 1600000000 ? (uint32_t)t : 0;   // 0 until SNTP has set the clock
}

LibraryFile* findFile(uint32_t id) {
  for (auto& f : files) if (f.id == id) return &f;
  return nullptr;
}

Card* findCardEntry(const String& uid) {
  for (auto& c : cards) if (c.uid == uid) return &c;
  return nullptr;
}

int usesOf(uint32_t id) {
  int n = 0;
  for (auto& c : cards) if (c.fileId == id) n++;
  return n;
}

bool loadFrom(const char* path) {
  File f = SD.open(path, FILE_READ);
  if (!f) return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();

  if (err) {
    Serial.printf("Library: %s is not valid JSON (%s)\n", path, err.c_str());
    return false;
  }

  files.clear();
  cards.clear();
  nextId = doc["next_id"] | 1;

  for (JsonObject o : doc["files"].as<JsonArray>()) {
    LibraryFile lf;
    lf.id = o["id"];
    lf.title = o["title"].as<String>();
    lf.filename = o["filename"].as<String>();
    lf.size = o["size"];
    lf.sha256 = o["sha256"].as<String>();
    lf.updated = o["updated"];
    if (lf.id) files.push_back(lf);
    if (lf.id >= nextId) nextId = lf.id + 1;
  }

  for (JsonObject o : doc["cards"].as<JsonArray>()) {
    Card c{ o["uid"].as<String>(), o["file_id"], o["label"].as<String>(), o["updated"] };
    if (c.uid.length()) cards.push_back(c);
  }

  return true;
}

// Writes a temporary file and swaps it in, so a power cut mid-write can't
// leave a half-written library. Call with the lock held.
bool save() {
  JsonDocument doc;
  doc["version"] = 1;
  doc["next_id"] = nextId;

  JsonArray fa = doc["files"].to<JsonArray>();
  for (auto& lf : files) {
    JsonObject o = fa.add<JsonObject>();
    o["id"] = lf.id;
    o["title"] = lf.title;
    o["filename"] = lf.filename;
    o["size"] = lf.size;
    o["sha256"] = lf.sha256;
    o["updated"] = lf.updated;
  }

  JsonArray ca = doc["cards"].to<JsonArray>();
  for (auto& c : cards) {
    JsonObject o = ca.add<JsonObject>();
    o["uid"] = c.uid;
    o["file_id"] = c.fileId;
    o["label"] = c.label;
    o["updated"] = c.updated;
  }

  SD.remove(LIBRARY_TMP);
  File f = SD.open(LIBRARY_TMP, FILE_WRITE);
  if (!f) {
    Serial.println("Library: could not write library.json.tmp");
    return false;
  }

  size_t written = serializeJson(doc, f);
  f.close();

  if (written == 0) {
    SD.remove(LIBRARY_TMP);
    return false;
  }

  SD.remove(LIBRARY_JSON);
  if (!SD.rename(LIBRARY_TMP, LIBRARY_JSON)) {
    Serial.println("Library: could not replace library.json");
    return false;
  }

  return true;
}

}  // namespace

namespace Library {

bool begin() {
  lock = xSemaphoreCreateMutex();

  if (!SD.exists(ROOT)) SD.mkdir(ROOT);
  if (!SD.exists(AUDIO_DIR)) SD.mkdir(AUDIO_DIR);
  SD.remove(UPLOAD_TMP);   // left over from an interrupted upload

  Guard g;

  // library.json missing but the .tmp present means power was lost
  // between the two steps of save(): the .tmp is the newest copy.
  if (loadFrom(LIBRARY_JSON) || loadFrom(LIBRARY_TMP)) {
    Serial.printf("Library: %u audio files, %u cards\n", (unsigned)files.size(), (unsigned)cards.size());
  } else {
    Serial.println("Library: starting empty");
  }

  // Drop entries whose audio was deleted from the card by hand.
  for (size_t i = 0; i < files.size();) {
    if (!SD.exists(audioPath(files[i].id))) {
      Serial.printf("Library: %s is missing, removing \"%s\"\n",
                    audioPath(files[i].id).c_str(), files[i].title.c_str());
      files.erase(files.begin() + i);
    } else {
      i++;
    }
  }

  return true;
}

String audioPath(uint32_t fileId) {
  return String(AUDIO_DIR) + "/" + String(fileId) + ".mp3";
}

String normaliseUid(const String& uid) {
  String out;
  for (size_t i = 0; i < uid.length(); i++) {
    char c = toupper(uid[i]);
    if (isxdigit(c)) out += c;
  }
  return out;
}

bool findCard(const String& uid, LibraryFile& file, String& label) {
  Guard g;
  Card* c = findCardEntry(uid);
  if (!c) return false;
  LibraryFile* f = findFile(c->fileId);
  if (!f) return false;
  file = *f;
  label = c->label;
  return true;
}

bool getFile(uint32_t fileId, LibraryFile& file) {
  Guard g;
  LibraryFile* f = findFile(fileId);
  if (!f) return false;
  file = *f;
  return true;
}

void noteUnknown(const String& uid) {
  Guard g;
  uint32_t ms = millis();

  for (auto& u : unknown) {
    if (u.uid == uid) {
      u.count++;
      u.lastMs = ms;
      u.lastSeen = now();
      return;
    }
  }

  if (unknown.size() >= MAX_UNKNOWN) {
    // Forget the one seen longest ago.
    size_t oldest = 0;
    for (size_t i = 1; i < unknown.size(); i++) {
      if (unknown[i].lastMs < unknown[oldest].lastMs) oldest = i;
    }
    unknown.erase(unknown.begin() + oldest);
  }

  unknown.push_back({ uid, 1, ms, ms, now(), now() });
}

void dismissUnknown(const String& uid) {
  Guard g;
  for (size_t i = 0; i < unknown.size(); i++) {
    if (unknown[i].uid == uid) {
      unknown.erase(unknown.begin() + i);
      return;
    }
  }
}

void noteScan(const String& uid) {
  Guard g;
  lastScanUid = uid;
  lastScanMs = millis();
}

bool lastScan(String& uid, uint32_t& agoSeconds) {
  Guard g;
  if (!lastScanUid.length()) return false;
  uid = lastScanUid;
  agoSeconds = (millis() - lastScanMs) / 1000;
  return true;
}

void fileJson(const LibraryFile& f, JsonObject o) {
  o["id"] = f.id;
  o["title"] = f.title;
  o["filename"] = f.filename;
  o["mime"] = "audio/mpeg";
  o["size"] = f.size;
  o["sha256"] = f.sha256;
  o["updated"] = f.updated;
  o["download_url"] = "/api/v1/files/" + String(f.id) + "/download";
}

void filesJson(JsonArray out) {
  Guard g;
  for (auto& f : files) {
    JsonObject o = out.add<JsonObject>();
    fileJson(f, o);
    o["uses"] = usesOf(f.id);
  }
}

void mappingsJson(JsonArray out) {
  Guard g;
  for (auto& c : cards) {
    LibraryFile* f = findFile(c.fileId);
    JsonObject o = out.add<JsonObject>();
    o["uid"] = c.uid;
    o["file_id"] = c.fileId;
    o["label"] = c.label;
    o["updated"] = c.updated;
    o["file_title"] = f ? f->title : String("(missing audio)");
  }
}

void failedJson(JsonArray out) {
  Guard g;
  uint32_t ms = millis();
  // Most recent first, like the server.
  std::vector<const Unknown*> sorted;
  for (auto& u : unknown) sorted.push_back(&u);
  std::sort(sorted.begin(), sorted.end(), [](const Unknown* a, const Unknown* b) { return a->lastMs > b->lastMs; });

  for (const Unknown* u : sorted) {
    JsonObject o = out.add<JsonObject>();
    o["uid"] = u->uid;
    o["count"] = u->count;
    o["first_seen"] = u->firstSeen;
    o["last_seen"] = u->lastSeen;
    o["ago"] = (ms - u->lastMs) / 1000;   // seconds; works without a clock
  }
}

bool addFile(const String& title, const String& filename, uint32_t size,
             const String& sha256, LibraryFile& out, String& error) {
  Guard g;
  LibraryFile f;
  f.id = nextId;
  f.title = title.length() ? title : filename;
  f.filename = filename;
  f.size = size;
  f.sha256 = sha256;
  f.updated = now();

  String path = audioPath(f.id);
  SD.remove(path);
  if (!SD.rename(UPLOAD_TMP, path)) {
    SD.remove(UPLOAD_TMP);
    error = "Could not save the file on the SD card.";
    return false;
  }

  nextId++;
  files.push_back(f);
  save();
  out = f;
  return true;
}

bool replaceFile(uint32_t fileId, const String& filename, uint32_t size,
                 const String& sha256, LibraryFile& out, String& error) {
  Guard g;
  LibraryFile* f = findFile(fileId);
  if (!f) {
    SD.remove(UPLOAD_TMP);
    error = "That audio file no longer exists.";
    return false;
  }

  String path = audioPath(fileId);
  SD.remove(path);
  if (!SD.rename(UPLOAD_TMP, path)) {
    SD.remove(UPLOAD_TMP);
    error = "Could not save the file on the SD card.";
    return false;
  }

  f->filename = filename;
  f->size = size;
  f->sha256 = sha256;
  f->updated = now();
  save();
  out = *f;
  return true;
}

bool renameFile(uint32_t fileId, const String& title, LibraryFile& out) {
  Guard g;
  LibraryFile* f = findFile(fileId);
  if (!f) return false;
  f->title = title;
  f->updated = now();
  save();
  out = *f;
  return true;
}

bool deleteFile(uint32_t fileId) {
  Guard g;
  for (size_t i = 0; i < files.size(); i++) {
    if (files[i].id != fileId) continue;

    SD.remove(audioPath(fileId));
    files.erase(files.begin() + i);

    for (size_t j = 0; j < cards.size();) {
      if (cards[j].fileId == fileId) cards.erase(cards.begin() + j);
      else j++;
    }

    save();
    return true;
  }
  return false;
}

bool assign(const String& uid, uint32_t fileId, const String& label, String& error) {
  Guard g;
  if (!uid.length()) {
    error = "Enter the card ID.";
    return false;
  }
  if (!findFile(fileId)) {
    error = "That audio file no longer exists.";
    return false;
  }

  Card* c = findCardEntry(uid);
  if (c) {
    c->fileId = fileId;
    c->label = label;
    c->updated = now();
  } else {
    cards.push_back({ uid, fileId, label, now() });
  }

  for (size_t i = 0; i < unknown.size(); i++) {
    if (unknown[i].uid == uid) {
      unknown.erase(unknown.begin() + i);
      break;
    }
  }

  save();
  return true;
}

bool unassign(const String& uid) {
  Guard g;
  for (size_t i = 0; i < cards.size(); i++) {
    if (cards[i].uid == uid) {
      cards.erase(cards.begin() + i);
      save();
      return true;
    }
  }
  return false;
}

uint64_t sdTotalBytes() { return SD.totalBytes(); }
uint64_t sdUsedBytes() { return SD.usedBytes(); }

}  // namespace Library
