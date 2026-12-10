#pragma once

// Over-the-air firmware updates for the Tapestry player.
//
// Three ways in, one install path:
//   1. Pull: the player reads a manifest.json for its channel ("latest" or
//      "edge", from GitHub releases, or any URL such as a Tapestry server),
//      downloads the .bin it names and installs it when nobody is listening.
//   2. Install now: the web portal asks for the available update right away.
//   3. Upload: the web portal streams a .bin from the browser.
// Every image is checked against the manifest's SHA-256 and ECDSA signature
// (see ota_pubkey.h) before the player will boot it, and a new image that
// doesn't come up healthy is rolled back by the bootloader.
//
// Sketch hooks: otaSetup() at the end of setup(), otaLoop(idle) in loop(),
// and ignore cards while otaBusy().

#include <Arduino.h>

// CI passes the release version with -DTAPESTRY_FW_VERSION="2026.12.10_1".
#ifndef TAPESTRY_FW_VERSION
#ifdef TAPESTRY_VERSION
#define TAPESTRY_FW_VERSION TAPESTRY_VERSION
#else
#define TAPESTRY_FW_VERSION "dev"
#endif
#endif

#define OTA_MANIFEST_LATEST "https://github.com/joeShuff/tapestry/releases/latest/download/manifest.json"
#define OTA_MANIFEST_EDGE   "https://github.com/joeShuff/tapestry/releases/download/edge/manifest.json"

enum OtaState : uint8_t {
  OTA_IDLE,
  OTA_CHECKING,
  OTA_DOWNLOADING,
  OTA_VERIFYING,
  OTA_REBOOTING,
  OTA_FAILED,
};

const char* otaVersion();

// Call once at the end of setup(), after Wi-Fi.
void otaSetup();

// Call every pass of loop(). idle = no card on the reader and nothing playing;
// an automatic install only starts after the player has been idle a while.
void otaLoop(bool idle);

// True while an image is being written. Don't start playback while it is.
bool otaBusy();

// Settings, kept in NVS namespace "ota".
String otaChannel();                   // "latest" (default), "edge" or "off"
void   otaSetChannel(const String& channel);
bool   otaAutoInstall();               // default true
void   otaSetAutoInstall(bool on);
bool   otaAllowUnsigned();             // manual uploads only; default false
void   otaSetAllowUnsigned(bool on);
String otaManifestUrl();               // channel URL unless a custom one is set
void   otaSetCustomManifestUrl(const String& url);   // "" = use the channel's

// Background jobs. Both return false if a job is already running.
bool otaCheckNow();
bool otaInstallAvailable();

// {"current","channel","auto","state","progress","available","latest","error","rolled_back"}
void otaStatusJson(String& out);

// Upload from the browser, in chunks. manifestJson is the release's
// manifest.json (for its sha256 and sig); pass nullptr for an unsigned image.
bool otaUploadBegin(size_t size);      // size 0 = unknown
bool otaUploadWrite(const uint8_t* data, size_t len);
bool otaUploadEnd(const char* manifestJson, String& error);   // reboots on success
void otaUploadAbort();

// <0, 0, >0 like strcmp. "yyyy.MM.dd" or "yyyy.MM.dd_rev"; anything else
// (such as "dev") sorts before every release.
int otaCompareVersions(const char* a, const char* b);
