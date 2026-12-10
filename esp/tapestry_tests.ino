
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <Adafruit_PN532.h>
#include <ESP8266Audio.h>
#include <AudioFileSourceSD.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
#include <mbedtls/sha256.h>
#include "ota.h"

// ==========================================
// TAPESTRY CONFIGURATION
// ==========================================

// Wi-Fi credentials
const char* WIFI_SSID = "REPLACE_WITH_WIFI_SSID";
const char* WIFI_PASSWORD = "REPLACE_WITH_WIFI_PASSWORD";

// Tapestry server
const char* SERVER_BASE_URL = "http://192.168.0.15:8120";

// NFC reader - PN532 I2C
constexpr int PN532_SDA = 8;
constexpr int PN532_SCL = 9;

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

// Audio volume (0.0 to 1.0)
constexpr float AUDIO_VOLUME = 0.20;

// ==========================================
// GLOBAL OBJECTS
// ==========================================

Adafruit_PN532 nfc(-1, -1, &Wire);

AudioGeneratorMP3* mp3 = nullptr;
AudioFileSourceSD* audioFile = nullptr;
AudioOutputI2S* audioOutput = nullptr;

String lastUID = "";
int missedCardReads = 0;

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
// PLAY AUDIO
// ==========================================

void playAudio(int fileID) {

  String filename = "/audio_" + String(fileID) + ".mp3";

  Serial.println("\nStarting playback...");
  Serial.println(filename);

  // Check the actual file on the SD card
  if (!SD.exists(filename)) {
    Serial.println("ERROR: Audio file does not exist!");
    return;
  }

  File checkFile = SD.open(filename, FILE_READ);

  if (!checkFile) {
    Serial.println("ERROR: Could not open audio file!");
    return;
  }

  size_t actualSize = checkFile.size();

  Serial.print("Actual file size: ");
  Serial.println(actualSize);

  checkFile.close();

  if (actualSize == 0) {
    Serial.println("ERROR: Audio file is empty!");
    return;
  }
  
  File testFile = SD.open(filename, FILE_READ);

  if (!testFile) {
    Serial.println("ERROR: Cannot open file for header check");
    return;
  }

  Serial.print("First 16 bytes: ");

  for (int i = 0; i < 16; i++) {
    int b = testFile.read();

    if (b < 0) break;

    if (b < 16) Serial.print("0");
    Serial.print(b, HEX);
    Serial.print(" ");
  }

  Serial.println();
  testFile.close();

  audioFile = new AudioFileSourceSD(filename.c_str());

  if (!audioFile->isOpen()) {
    Serial.println("ERROR: AudioFileSourceSD could not open file!");
    delete audioFile;
    audioFile = nullptr;
    return;
  }

  Serial.print("Audio source size: ");
  Serial.println(audioFile->getSize());

  audioOutput = new AudioOutputI2S();

  audioOutput->SetPinout(
    I2S_BCLK,
    I2S_LRC,
    I2S_DOUT
  );

  audioOutput->SetGain(AUDIO_VOLUME);

  mp3 = new AudioGeneratorMP3();

  Serial.println("Initialising MP3 decoder...");

  if (!mp3->begin(audioFile, audioOutput)) {
    Serial.println("ERROR: Could not start MP3 decoder!");
  } else {

    Serial.println("MP3 decoder started.");

    while (mp3->isRunning()) {
      if (!mp3->loop()) {
        Serial.println("MP3 decoder loop returned false.");
        Serial.print("Audio file position: ");
        Serial.println(audioFile->getPos());

        mp3->stop();
      }
    }

    Serial.println("Playback finished.");
  }

  delete mp3;
  delete audioFile;
  delete audioOutput;

  mp3 = nullptr;
  audioFile = nullptr;
  audioOutput = nullptr;
}

// ==========================================
// HANDLE NFC CARD
// ==========================================

void handleCard(String uid) {

  Serial.println("\n================================");
  Serial.println("       NFC CARD DETECTED");
  Serial.println("================================");

  Serial.print("UID: ");
  Serial.println(uid);

  if (otaBusy()) {
    Serial.println("Firmware update in progress, ignoring card.");
    return;
  }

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

  playAudio(fileID);
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("================================");
  Serial.println("       TAPESTRY PLAYER");
  Serial.println("================================");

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

  // Initialise NFC
  Serial.println("\nInitialising PN532...");

  Wire.begin(PN532_SDA, PN532_SCL);

  nfc.begin();

  uint32_t version = nfc.getFirmwareVersion();

  if (!version) {
    Serial.println("ERROR: PN532 not detected!");
    while (true) delay(1000);
  }

  Serial.println("PN532 detected!");

  nfc.SAMConfig();

  Serial.println("NFC reader ready!");

  // Connect Wi-Fi
  connectWiFi();

  // Over-the-air updates (see OTA.md)
  otaSetup();

  Serial.println("\nTapestry is ready!");
  Serial.println("Waiting for NFC card...");
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  // Playback blocks inside handleCard, so getting here with no card on the
  // reader means the player is idle.
  otaLoop(lastUID == "");

  uint8_t uid[7];
  uint8_t uidLength;

  bool success = nfc.readPassiveTargetID(
    PN532_MIFARE_ISO14443A,
    uid,
    &uidLength,
    500
  );

  if (success) {

    missedCardReads = 0;

    String uidString = "";

    for (uint8_t i = 0; i < uidLength; i++) {
      if (uid[i] < 0x10) {
        uidString += "0";
      }

      uidString += String(uid[i], HEX);
    }

    uidString.toUpperCase();

    // Only trigger once while the same card remains present.
    if (uidString != lastUID) {
      lastUID = uidString;
      handleCard(uidString);
    }

  } else {

    missedCardReads++;

    // Require multiple missed reads before considering
    // the card removed.
    if (missedCardReads >= 3 && lastUID != "") {
      Serial.println("\nNFC card removed.");
      lastUID = "";
      missedCardReads = 0;
    }
  }
}
