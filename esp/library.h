// The player's own audio library and card map, kept on the SD card.
//
//   /tapestry/library.json        files, card mappings and the next file id
//   /tapestry/audio/<id>.mp3      uploaded audio
//   /tapestry/upload.tmp          an upload in progress
//
// Everything is held in RAM and saved to library.json after each change.
// All functions are safe to call from the main loop and the web server task.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

struct LibraryFile {
  uint32_t id = 0;
  String title;
  String filename;      // the name it was uploaded with
  uint32_t size = 0;
  String sha256;
  uint32_t updated = 0; // unix time, or 0 if the clock wasn't set yet
};

namespace Library {
  constexpr const char* ROOT = "/tapestry";
  constexpr const char* UPLOAD_TMP = "/tapestry/upload.tmp";

  bool begin();   // call after SD.begin()

  String audioPath(uint32_t fileId);

  // Card lookup for the player. Returns false for an unknown card.
  bool findCard(const String& uid, LibraryFile& file, String& label);
  bool getFile(uint32_t fileId, LibraryFile& file);

  // Unknown cards, for the portal's Waiting tab. Kept in RAM only.
  void noteUnknown(const String& uid);
  void dismissUnknown(const String& uid);

  // Every scan, known or not, so "Add card" can offer the last card tapped.
  void noteScan(const String& uid);
  bool lastScan(String& uid, uint32_t& agoSeconds);

  // Portal JSON, matching the Tapestry server's /api/v1 shapes.
  void filesJson(JsonArray out);
  void mappingsJson(JsonArray out);
  void failedJson(JsonArray out);
  void fileJson(const LibraryFile& f, JsonObject out);

  // Moves the finished upload at UPLOAD_TMP into the library.
  bool addFile(const String& title, const String& filename, uint32_t size,
               const String& sha256, LibraryFile& out, String& error);
  bool replaceFile(uint32_t fileId, const String& filename, uint32_t size,
                   const String& sha256, LibraryFile& out, String& error);
  bool renameFile(uint32_t fileId, const String& title, LibraryFile& out);
  bool deleteFile(uint32_t fileId);   // also removes the cards that used it

  bool assign(const String& uid, uint32_t fileId, const String& label, String& error);
  bool unassign(const String& uid);

  String normaliseUid(const String& uid);   // "04:a1 b2" -> "04A1B2"

  uint64_t sdTotalBytes();
  uint64_t sdUsedBytes();
}
