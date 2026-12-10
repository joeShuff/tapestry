#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <SD.h>
#include <ESP8266Audio.h>
#include <AudioFileSourceSD.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
#include <mbedtls/sha256.h>
#include <driver/rtc_io.h>

// Wi-Fi credentials live in secrets.h, which git ignores.
// Copy secrets.example.h to secrets.h and fill it in.
#include "secrets.h"

// ==========================================
// TAPESTRY CONFIGURATION
// ==========================================

// Tapestry server
const char* SERVER_BASE_URL = "http://192.168.0.15:8120";

// NFC readers - two PN532s in I2C mode. They share a fixed I2C address,
// so each has its own bus. The figure reader can be left off; the player
// runs with whichever readers it finds.
constexpr int PN532_SDA = 8;          // card slot reader (Wire)
constexpr int PN532_SCL = 9;
constexpr int PN532_FIGURE_SDA = 14;  // figure dock reader (Wire1)
constexpr int PN532_FIGURE_SCL = 47;

// Audio - MAX98357A
constexpr int I2S_BCLK = 15;
constexpr int I2S_LRC  = 16;
constexpr int I2S_DOUT = 17;

// SD card SPI
// These are the original pins we tested.
// Change these if your final working wiring differs.
constexpr int SD_CS   = 4;
constexpr int SD_SCK  = 6;
constexpr int SD_MOSI = 5;
constexpr int SD_MISO = 7;

// Buttons: each one goes between its pin and GND (internal pull-ups, no resistors).
// These avoid the
// NFC, amp, both SD wirings, the strapping pins, USB and the board's flash/PSRAM.
// The power button must be an RTC pin (GPIO 0-21) so it can wake the board.
constexpr int BTN_POWER        = 2;   // hold to sleep, press to wake
constexpr int BTN_PLAY_PAUSE   = 42;
constexpr int BTN_SKIP_BACK    = 41;
constexpr int BTN_SKIP_FORWARD = 40;
constexpr int BTN_VOLUME_DOWN  = 39;
constexpr int BTN_VOLUME_UP    = 38;

// Volume in percent: 20 matches the old AUDIO_VOLUME of 0.20.
constexpr int START_VOLUME = 20;
constexpr int MAX_VOLUME   = 60;      // the volume buttons won't go above this
constexpr int VOLUME_STEP  = 5;

constexpr uint32_t SKIP_SECONDS   = 30;
constexpr uint32_t REWIND_SECONDS = 2;    // backs up this far when a card resumes
constexpr uint32_t POWER_HOLD_MS  = 3000;

// NFC polling. The readers take turns, one poll every NFC_POLL_GAP_MS.
// A tag counts as lifted when its reader hasn't seen it for NFC_REMOVE_MS.
constexpr uint16_t NFC_TIMEOUT_MS  = 100;   // longest wait for one PN532 reply
constexpr uint8_t  NFC_RETRIES     = 1;     // PN532 search retries per poll (0xFF = forever)
constexpr uint32_t NFC_POLL_GAP_MS = 100;   // raise to 300-500 on battery
constexpr uint32_t NFC_REMOVE_MS   = 700;

// When the playing tag is lifted and the other reader still has a tag,
// true plays that one (from where it was), false pauses until a tag is placed.
constexpr bool FALLBACK_TO_OTHER_TAG = true;

// How many tags remember where they were, so swapping between a card and a
// figure carries on where each one stopped.
constexpr int BOOKMARKS = 4;

#include "nfc_readers.h"

// ==========================================
// GLOBAL OBJECTS
// ==========================================

// Audio objects. The audio task and the main loop both use these,
// so only touch them while holding audioLock.
AudioGeneratorMP3* mp3 = nullptr;
AudioFileSourceSD* audioFile = nullptr;
AudioOutputI2S* audioOutput = nullptr;
SemaphoreHandle_t audioLock;
volatile bool trackEnded = false;   // set by the audio task when the decoder stops

// Player state (main loop only)
String lastUID = "";            // tag that should be playing now (see pollReaders)
String loadedUID = "";          // card whose audio is loaded, playing or paused
int loadedFile = -1;
size_t loadedSize = 0;
uint32_t bytesPerSecond = 16000;   // estimated from the MP3 header; used for skip and rewind
bool playing = false;
uint32_t resumeByte = 0;        // where to carry on when paused
int volume = START_VOLUME;

// Where recently played tags stopped, so going back to one carries on.
struct Bookmark {
  String uid;
  int file;
  uint32_t pos;
  uint32_t usedAt;
};
Bookmark bookmarks[BOOKMARKS];

// Kept in RTC memory, which survives the power button's deep sleep,
// so the card resumes where it was and the volume stays as it was.
RTC_DATA_ATTR char sleepUID[32] = "";
RTC_DATA_ATTR int sleepFile = -1;
RTC_DATA_ATTR uint32_t sleepByte = 0;
RTC_DATA_ATTR int sleepVolume = -1;

enum Action : uint8_t { PLAY_PAUSE, SKIP_BACK, SKIP_FORWARD, VOLUME_DOWN, VOLUME_UP, POWER };
const char* ACTION_NAMES[] = { "play/pause", "skip back", "skip forward", "volume down", "volume up", "power" };
QueueHandle_t buttonEvents;

// ==========================================
// WIFI
// ==========================================

bool connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  Serial.println("Connecting to Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");

    if (millis() - start > 20000) {
      Serial.println("\nWi-Fi connection failed!");
      return false;
    }
  }

  Serial.println("\nWi-Fi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  return true;
}

// ==========================================
// SHA-256 HELPERS
// ==========================================

String hashToString(uint8_t* hash) {
  char output[65];

  for (int i = 0; i < 32; i++) {
    sprintf(output + (i * 2), "%02x", hash[i]);
  }

  output[64] = '\0';
  return String(output);
}

// ==========================================
// SERVER URL HELPER
// ==========================================

String makeServerURL(String path) {
  String base = SERVER_BASE_URL;

  if (base.endsWith("/")) {
    base.remove(base.length() - 1);
  }

  if (!path.startsWith("/")) {
    path = "/" + path;
  }

  return base + path;
}

// ==========================================
// LOOK UP NFC CARD
// ==========================================

bool lookupCard(String uid, int& fileID, String& title,
                String& downloadURL, String& expectedHash,
                size_t& expectedSize) {

  if (!connectWiFi()) {
    return false;
  }

  String url = makeServerURL("/api/v1/tokens/" + uid);

  Serial.println("\nLooking up card...");
  Serial.println(url);

  HTTPClient http;
  http.setTimeout(15000);

  if (!http.begin(url)) {
    Serial.println("Could not connect to server.");
    return false;
  }

  int response = http.GET();

  if (response != HTTP_CODE_OK) {
    Serial.print("Server returned HTTP ");
    Serial.println(response);

    http.end();
    return false;
  }

  String responseBody = http.getString();
  http.end();

  DynamicJsonDocument doc(2048);

  DeserializationError error =
    deserializeJson(doc, responseBody);

  if (error) {
    Serial.print("JSON error: ");
    Serial.println(error.c_str());
    return false;
  }

  JsonObject file = doc["file"];

  if (file.isNull()) {
    Serial.println("No audio file assigned to this card.");
    return false;
  }

  fileID = file["id"].as<int>();
  title = file["title"].as<String>();
  expectedHash = file["sha256"].as<String>();
  expectedSize = file["size"].as<size_t>();

  String relativeURL = file["download_url"].as<String>();
  downloadURL = makeServerURL(relativeURL);

  String filename = file["filename"].as<String>();

  if (!filename.endsWith(".mp3") &&
      !filename.endsWith(".MP3")) {
    Serial.println("Unsupported format. This firmware currently supports MP3 only.");
    return false;
  }

  Serial.println("Card found!");
  Serial.print("Title: ");
  Serial.println(title);
  Serial.print("File ID: ");
  Serial.println(fileID);
  Serial.print("Size: ");
  Serial.println(expectedSize);
  Serial.print("SHA-256: ");
  Serial.println(expectedHash);

  return true;
}

// ==========================================
// DOWNLOAD AUDIO TO SD CARD
// ==========================================

bool downloadAudio(int fileID, String downloadURL,
                   String expectedHash, size_t expectedSize) {

  String filename = "/audio_" + String(fileID) + ".mp3";
  String tempFilename = filename + ".tmp";
  String hashFilename = "/audio_" + String(fileID) + ".sha256";

  // Check whether we already have the correct version.
  if (SD.exists(filename) && SD.exists(hashFilename)) {
    File hashFile = SD.open(hashFilename, FILE_READ);

    if (hashFile) {
      String cachedHash = hashFile.readString();
      cachedHash.trim();
      hashFile.close();

      if (cachedHash.equalsIgnoreCase(expectedHash)) {
        Serial.println("Audio already cached on SD card.");
        return true;
      }
    }
  }

  Serial.println("\nDownloading audio...");
  Serial.println(downloadURL);

  HTTPClient http;
  http.setTimeout(30000);

  if (!http.begin(downloadURL)) {
    Serial.println("Could not open download URL.");
    return false;
  }

  int response = http.GET();

  if (response != HTTP_CODE_OK) {
    Serial.print("Download failed. HTTP ");
    Serial.println(response);
    http.end();
    return false;
  }

  WiFiClient* stream = http.getStreamPtr();

  SD.remove(tempFilename);

  File outputFile = SD.open(tempFilename, FILE_WRITE);

  if (!outputFile) {
    Serial.println("Could not create temporary file on SD.");
    http.end();
    return false;
  }

  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);

  uint8_t buffer[1024];
  size_t downloaded = 0;
  unsigned long lastData = millis();

  while (downloaded < expectedSize) {

    int available = stream->available();

    if (available > 0) {
      size_t toRead = min((size_t)available, sizeof(buffer));

      int bytesRead = stream->readBytes(buffer, toRead);

      if (bytesRead > 0) {
        size_t written = outputFile.write(buffer, bytesRead);

        if (written != (size_t)bytesRead) {
          Serial.println("SD card write error!");
          outputFile.close();
          http.end();
          mbedtls_sha256_free(&sha);
          SD.remove(tempFilename);
          return false;
        }

        mbedtls_sha256_update(
          &sha, buffer, bytesRead
        );

        downloaded += bytesRead;
        lastData = millis();

        Serial.printf(
          "\rDownloaded: %u / %u bytes (%u%%)",
          (unsigned int)downloaded,
          (unsigned int)expectedSize,
          (unsigned int)(downloaded * 100 / expectedSize)
        );
      }
    } else {
      if (!http.connected() || millis() - lastData > 30000) {
        Serial.println("\nDownload connection lost.");
        outputFile.close();
        http.end();
        mbedtls_sha256_free(&sha);
        SD.remove(tempFilename);
        return false;
      }

      delay(1);
    }
  }

  Serial.println();

  outputFile.flush();
  outputFile.close();
  http.end();

  uint8_t hash[32];

  mbedtls_sha256_finish(&sha, hash);
  mbedtls_sha256_free(&sha);

  String actualHash = hashToString(hash);

  Serial.print("Downloaded SHA-256: ");
  Serial.println(actualHash);

  if (!actualHash.equalsIgnoreCase(expectedHash)) {
    Serial.println("ERROR: SHA-256 verification failed!");
    SD.remove(tempFilename);
    return false;
  }

  // Replace the cached file only after verification succeeds.
  SD.remove(filename);

  if (!SD.rename(tempFilename, filename)) {
    Serial.println("Could not rename downloaded file.");
    SD.remove(tempFilename);
    return false;
  }

  SD.remove(hashFilename);

  File hashFile = SD.open(hashFilename, FILE_WRITE);

  if (hashFile) {
    hashFile.println(actualHash);
    hashFile.close();
  }

  Serial.println("Download complete and verified!");

  return true;
}

// ==========================================
// AUDIO
// ==========================================

String audioPath(int fileID) {
  return "/audio_" + String(fileID) + ".mp3";
}

// Runs on its own task so audio keeps flowing while the main loop
// polls NFC and handles buttons.
void audioTask(void*) {
  for (;;) {
    xSemaphoreTake(audioLock, portMAX_DELAY);

    if (mp3 && mp3->isRunning() && !mp3->loop()) {
      // Also reached at the normal end of a file.
      Serial.print("MP3 decoder loop returned false. Position before stop: ");
      Serial.print(audioFile->getPos());
      Serial.print(" / ");
      Serial.print(audioFile->getSize());
      Serial.print(", source still open: ");
      Serial.println(audioFile->isOpen());

      mp3->stop();
      trackEnded = true;
    }

    xSemaphoreGive(audioLock);
    vTaskDelay(1);
  }
}

// Bytes per second from the first MP3 frame header (after any ID3 tag).
// Exact for constant bitrate files, close enough for VBR.
uint32_t estimateBytesPerSecond(File& f) {
  static const uint16_t MPEG1_L3[]  = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
  static const uint16_t MPEG2_L3[]  = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
  static uint8_t buf[4096];

  uint32_t offset = 0;
  f.seek(0);

  if (f.read(buf, 10) == 10 && buf[0] == 'I' && buf[1] == 'D' && buf[2] == '3') {
    offset = 10 + (((uint32_t)(buf[6] & 0x7F) << 21) | ((uint32_t)(buf[7] & 0x7F) << 14) |
                   ((uint32_t)(buf[8] & 0x7F) << 7) | (buf[9] & 0x7F));
  }

  f.seek(offset);
  int n = f.read(buf, sizeof(buf));

  for (int i = 0; i + 2 < n; i++) {
    if (buf[i] != 0xFF || (buf[i + 1] & 0xE0) != 0xE0) continue;

    int version = (buf[i + 1] >> 3) & 3;   // 3 = MPEG1, 2 = MPEG2, 0 = MPEG2.5
    int layer   = (buf[i + 1] >> 1) & 3;   // 1 = Layer III
    int index   = buf[i + 2] >> 4;

    if (layer != 1 || version == 1 || index == 0 || index == 15) continue;

    uint16_t kbps = version == 3 ? MPEG1_L3[index] : MPEG2_L3[index];
    return kbps * 125;  // kbit/s to bytes/s
  }

  Serial.println("Could not read the MP3 bitrate; assuming 128 kbps for skipping.");
  return 16000;
}

// Stops whatever is playing and returns the byte position it reached.
uint32_t stopPlayback() {
  uint32_t pos = 0;

  xSemaphoreTake(audioLock, portMAX_DELAY);

  if (audioFile && audioFile->isOpen()) {
    pos = audioFile->getPos();   // read before stop(): stopping closes the source
  }

  if (mp3) {
    if (mp3->isRunning()) mp3->stop();
    delete mp3;
    mp3 = nullptr;
  }

  if (audioFile) {
    delete audioFile;
    audioFile = nullptr;
  }

  trackEnded = false;
  xSemaphoreGive(audioLock);

  playing = false;
  return pos;
}

bool startPlayback(int fileID, uint32_t startByte) {
  stopPlayback();

  String filename = audioPath(fileID);

  Serial.println("\nStarting playback...");
  Serial.println(filename);

  File f = SD.open(filename, FILE_READ);

  if (!f) {
    Serial.println("ERROR: Could not open audio file!");
    return false;
  }

  size_t size = f.size();
  uint32_t bps = estimateBytesPerSecond(f);
  f.close();

  Serial.printf("File size: %u, bitrate: %u kbps, starting at byte %u\n",
                (unsigned int)size, (unsigned int)(bps / 125), (unsigned int)startByte);

  if (size == 0) {
    Serial.println("ERROR: Audio file is empty!");
    return false;
  }

  if (startByte >= size) startByte = 0;

  xSemaphoreTake(audioLock, portMAX_DELAY);

  audioFile = new AudioFileSourceSD(filename.c_str());
  bool ok = audioFile->isOpen();

  if (!ok) {
    Serial.println("ERROR: AudioFileSourceSD could not open file!");
  } else {
    // Diagnostic: prove the source can supply data before the decoder starts.
    uint8_t test[16];
    audioFile->seek(startByte, SEEK_SET);
    uint32_t got = audioFile->read(test, sizeof(test));

    Serial.printf("Source read %u bytes:", (unsigned int)got);
    for (uint32_t i = 0; i < got; i++) Serial.printf(" %02X", test[i]);
    Serial.println();

    ok = audioFile->seek(startByte, SEEK_SET);
    if (!ok) Serial.println("ERROR: Could not seek the audio source!");
  }

  if (ok) {
    mp3 = new AudioGeneratorMP3();
    ok = mp3->begin(audioFile, audioOutput);
    Serial.println(ok ? "MP3 decoder started." : "ERROR: Could not start MP3 decoder!");
  }

  if (!ok) {
    delete mp3;
    delete audioFile;
    mp3 = nullptr;
    audioFile = nullptr;
  }

  xSemaphoreGive(audioLock);

  loadedFile = fileID;
  loadedSize = size;
  bytesPerSecond = bps;
  playing = ok;
  return ok;
}

void resumePlayback() {
  uint32_t rewind = REWIND_SECONDS * bytesPerSecond;
  startPlayback(loadedFile, resumeByte > rewind ? resumeByte - rewind : 0);
}

void pausePlayback() {
  resumeByte = stopPlayback();
  Serial.printf("Paused at byte %u\n", (unsigned int)resumeByte);
}

void setVolume(int value) {
  volume = constrain(value, 0, MAX_VOLUME);

  xSemaphoreTake(audioLock, portMAX_DELAY);
  audioOutput->SetGain(volume / 100.0f);
  xSemaphoreGive(audioLock);

  Serial.printf("Volume %d%%\n", volume);
}

// ==========================================
// BUTTONS
// ==========================================

struct Button {
  int pin;
  Action action;
  bool repeat;        // keeps firing while held (volume)
  uint32_t holdMs;    // fires only after this long held (power); 0 fires on press
  bool down;
  bool lastRaw;
  uint32_t rawChangedAt;
  uint32_t pressedAt;
  uint32_t nextRepeat;
  bool fired;
};

Button buttons[] = {
  { BTN_POWER,        POWER,        false, POWER_HOLD_MS },
  { BTN_PLAY_PAUSE,   PLAY_PAUSE,   false, 0 },
  { BTN_SKIP_BACK,    SKIP_BACK,    false, 0 },
  { BTN_SKIP_FORWARD, SKIP_FORWARD, false, 0 },
  { BTN_VOLUME_DOWN,  VOLUME_DOWN,  true,  0 },
  { BTN_VOLUME_UP,    VOLUME_UP,    true,  0 },
};

void sendAction(Action action) {
  xQueueSend(buttonEvents, &action, 0);
}

// Polls every 10 ms so short presses aren't missed while the main loop
// waits on the NFC reader or the network.
void buttonTask(void*) {
  for (;;) {
    uint32_t now = millis();

    for (Button& b : buttons) {
      bool raw = digitalRead(b.pin) == LOW;

      if (raw != b.lastRaw) {
        b.lastRaw = raw;
        b.rawChangedAt = now;
      }

      if (raw != b.down && now - b.rawChangedAt >= 30) {   // debounced change
        b.down = raw;

        if (b.down) {
          b.pressedAt = now;
          b.nextRepeat = now + 400;
          if (b.holdMs == 0) sendAction(b.action);
        } else {
          b.fired = false;
        }
      }

      if (b.down && b.repeat && (int32_t)(now - b.nextRepeat) >= 0) {
        sendAction(b.action);
        b.nextRepeat = now + 150;
      }

      if (b.down && b.holdMs && !b.fired && now - b.pressedAt >= b.holdMs) {
        b.fired = true;
        sendAction(b.action);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void setupButtons() {
  for (Button& b : buttons) {
    pinMode(b.pin, INPUT_PULLUP);
    b.down = b.lastRaw = digitalRead(b.pin) == LOW;
    // A button already down at boot (the power button that woke us)
    // must be released before it counts.
    b.fired = b.down;
  }

  buttonEvents = xQueueCreate(16, sizeof(Action));
  xTaskCreate(buttonTask, "buttons", 3072, nullptr, 2, nullptr);
}

void powerOff() {
  Serial.println("\nPowering off. Press the power button to wake.");

  if (playing) pausePlayback();

  strlcpy(sleepUID, loadedUID.c_str(), sizeof(sleepUID));
  sleepFile = loadedFile;
  sleepByte = resumeByte;
  sleepVolume = volume;

  while (digitalRead(BTN_POWER) == LOW) delay(10);   // sleeping while held would wake straight away
  delay(50);

  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  rtc_gpio_pullup_en((gpio_num_t)BTN_POWER);
  rtc_gpio_pulldown_dis((gpio_num_t)BTN_POWER);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BTN_POWER, 0);

  Serial.flush();
  esp_deep_sleep_start();
}

void handleButton(Action action) {
  Serial.print("Button: ");
  Serial.println(ACTION_NAMES[action]);

  switch (action) {
    case VOLUME_UP:
      setVolume(volume + VOLUME_STEP);
      break;

    case VOLUME_DOWN:
      setVolume(volume - VOLUME_STEP);
      break;

    case PLAY_PAUSE:
      if (playing) {
        pausePlayback();
      } else if (lastUID != "" && lastUID == loadedUID) {
        resumePlayback();   // also replays a finished track from the start
      } else {
        Serial.println("Place a card to play.");
      }
      break;

    case SKIP_BACK:
    case SKIP_FORWARD: {
      if (!playing) break;

      xSemaphoreTake(audioLock, portMAX_DELAY);
      uint32_t pos = audioFile ? audioFile->getPos() : 0;
      xSemaphoreGive(audioLock);

      uint32_t jump = SKIP_SECONDS * bytesPerSecond;

      if (action == SKIP_BACK) {
        startPlayback(loadedFile, pos > jump ? pos - jump : 0);
      } else if (pos + jump < loadedSize) {
        startPlayback(loadedFile, pos + jump);
      } else {
        stopPlayback();
        resumeByte = 0;
        Serial.println("Skipped past the end.");
      }
      break;
    }

    case POWER:
      powerOff();
      break;
  }
}

// ==========================================
// HANDLE NFC CARD
// ==========================================

void saveBookmark() {
  if (loadedUID == "" || loadedFile < 0) return;

  Bookmark* slot = &bookmarks[0];

  for (Bookmark& b : bookmarks) {
    if (b.uid == loadedUID) { slot = &b; break; }
    if (b.usedAt < slot->usedAt) slot = &b;   // otherwise reuse the oldest
  }

  *slot = { loadedUID, loadedFile, resumeByte, millis() };
}

bool takeBookmark(const String& uid, int& file, uint32_t& pos) {
  for (Bookmark& b : bookmarks) {
    if (b.uid != "" && b.uid == uid) {
      file = b.file;
      pos = b.pos;
      b.uid = "";
      return true;
    }
  }

  return false;
}

void handleCard(String uid) {

  Serial.println("\n================================");
  Serial.println("       NFC CARD DETECTED");
  Serial.println("================================");

  Serial.print("UID: ");
  Serial.println(uid);

  // Same card back on the reader: carry on where it stopped.
  if (uid == loadedUID && loadedFile >= 0) {
    Serial.println("Resuming.");
    resumePlayback();
    return;
  }

  // Switching tags: remember where this one was.
  if (playing) resumeByte = stopPlayback();
  saveBookmark();

  // A tag played recently (e.g. the figure, after the card is pulled out)
  // carries on where it stopped.
  int file;
  uint32_t pos;

  if (takeBookmark(uid, file, pos)) {
    Serial.println("Resuming from bookmark.");
    loadedUID = uid;
    loadedFile = file;
    resumeByte = pos;
    resumePlayback();
    return;
  }

  stopPlayback();
  loadedUID = "";
  loadedFile = -1;
  resumeByte = 0;

  int fileID;
  String title;
  String downloadURL;
  String expectedHash;
  size_t expectedSize;

  if (!lookupCard(
        uid,
        fileID,
        title,
        downloadURL,
        expectedHash,
        expectedSize
      )) {
    Serial.println("Card lookup failed.");
    return;
  }

  Serial.print("Playing: ");
  Serial.println(title);

  if (!downloadAudio(
        fileID,
        downloadURL,
        expectedHash,
        expectedSize
      )) {
    Serial.println("Could not obtain audio.");
    return;
  }

  loadedUID = uid;
  startPlayback(fileID, 0);
}

void handleCardRemoved() {
  Serial.println("\nNFC card removed.");

  if (playing) {
    pausePlayback();
  }
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);
  audioLogger = &Serial;
  delay(1500);

  Serial.println();
  Serial.println("================================");
  Serial.println("       TAPESTRY PLAYER");
  Serial.println("================================");

  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0 && sleepVolume >= 0) {
    Serial.println("Woken by the power button.");
    loadedUID = sleepUID;
    loadedFile = sleepFile;
    resumeByte = sleepByte;
    volume = sleepVolume;
  }

  setupButtons();

  // Initialise SD card
  Serial.println("\nInitialising SD card...");

  SPI.begin(
    SD_SCK,
    SD_MISO,
    SD_MOSI,
    SD_CS
  );

  if (!SD.begin(SD_CS, SPI, 10000000)) {
    Serial.println("ERROR: SD card initialisation failed!");
    while (true) delay(1000);
  }

  Serial.println("SD card ready!");

  // Initialise audio
  audioLock = xSemaphoreCreateMutex();
  audioOutput = new AudioOutputI2S();
  audioOutput->SetPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  setVolume(volume);
  xTaskCreatePinnedToCore(audioTask, "audio", 8192, nullptr, 2, nullptr, 0);

  // Initialise the NFC readers
  setupReaders();

  // Connect Wi-Fi
  connectWiFi();

  Serial.println("\nTapestry is ready!");
  Serial.println("Waiting for a card or a figure...");
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  Action action;

  while (xQueueReceive(buttonEvents, &action, 0) == pdTRUE) {
    handleButton(action);
  }

  if (trackEnded) {
    stopPlayback();
    resumeByte = 0;   // play/pause, or the card placed again, starts it over
    Serial.println("Playback finished.");
  }

  // Both readers feed one "what should play" answer; see nfc_readers.h.
  String active = pollReaders();

  if (active != lastUID) {
    lastUID = active;

    if (active == "") {
      handleCardRemoved();
    } else {
      handleCard(active);
    }
  }
}
