/*
 * OTA update over WiFi.
 *
 * Send 'u' over Serial to download an update from an HTTP server and reboot
 * to install it.  The downloaded sketch replaces this one, so it must contain
 * OTA code too if you want to keep updating it over the air.
 *
 * Build the update (e.g. Blink) with Sketch > Export Compiled Binary
 * (arduino-cli: compile -e) and serve its build folder:
 *
 *   python3 -m http.server 8000 --directory <sketch folder>/build/<fqbn>
 *
 * On boards booted by MCUboot, sketch and full updates are the
 * same: serve "<sketch>.ino.signed.elf-zsk.bin" (".ino.signed.bin-zsk.bin"
 * with link_mode=static) for either.  The update must call ota_confirm(), or
 * MCUboot swaps this sketch back and it downloads the update again: see the
 * README.
 *
 * Needs the ArduinoHttpClient library.  See libraries/OTA/README.md for
 * details.
 *
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <ArduinoHttpClient.h>
#include <bootloader_info.h>
#include <ota.h>
#include <ZephyrClient.h>
#include <WiFi.h>
#include "arduino_secrets.h"

// 0: update the sketch only, 1: update loader + sketch
#define OTA_FULL 0

// IP address of the computer running the HTTP server (not the board's)
const char server[] = "192.168.1.100";
const uint16_t port = 8000;

// File to download from the server.  "Blink" is only an example: replace it
// with the name of the sketch you exported as the update, keeping the
// ".ino.elf-zsk.bin" suffix (sketch only) or ".ino.elf-zsk.bin-bundle.bin"
// suffix (loader + sketch) that the build adds.
#if OTA_FULL
const char path[] = "/Blink.ino.elf-zsk.bin-bundle.bin";
#define OTA_TYPE     OTA_LOADER
#define ota_ready    ota_loader_ready
#define ota_start    ota_loader_start
#else
const char path[] = "/Blink.ino.elf-zsk.bin";
#define OTA_TYPE     OTA_SKETCH
#define ota_ready    ota_sketch_ready
#define ota_start    ota_sketch_start
#endif

ZephyrClient client;

// Install updates only with an MCUboot newer than 2.5.1+2 (v2.5.1-arduino2):
// one that reports no version (0) is older still, update it with the
// bootloader updater. Boards without MCUboot have no such limit.
bool bootloaderCanUpdate() {
#if defined(CONFIG_BOOTLOADER_MCUBOOT)
  if (bootloaderVersion() <= BOOTLOADER_VERSION(2, 5, 1, 2)) {
    Serial.println("OTA needs an MCUboot newer than 2.5.1+2: update the bootloader");
    return false;
  }
#endif
  return true;
}

// Download the update into the staging area with ArduinoHttpClient.
// Returns the number of bytes downloaded, or -1 on error.
long download() {
  HttpClient http(client, server, port);

  if (http.get(path) != HTTP_SUCCESS || http.responseStatusCode() != 200 ||
      http.skipResponseHeaders() != HTTP_SUCCESS) {
    Serial.println("HTTP request failed");
    return -1;
  }
  long length = http.contentLength();
  if (length <= 0 || ota_write_begin(OTA_TYPE, length) < 0) {
    Serial.println("Cannot start the update");
    return -1;
  }

  uint8_t buf[512];
  int err = 0;
  unsigned long last = millis();
  while (err == 0 && !http.endOfBodyReached() && millis() - last < 10000) {
    int avail = http.available();
    if (avail > 0) {
      int got = http.read(buf, min(avail, (int)sizeof(buf)));
      if (got <= 0) {
        continue;
      }
      err = ota_write(buf, got);
      last = millis();
    } else if (!http.connected()) {
      break;
    } else {
      delay(1);
    }
  }
  http.stop();

  // fails, and deletes the partial file, if the download was cut short
  if (ota_write_end() < 0 || err < 0) {
    Serial.println("Download failed");
    return -1;
  }
  return length;
}

void setup() {
  Serial.begin(115200);
  // Don't wait forever: an update must confirm itself even with nobody watching
  while (!Serial && millis() < 5000) {
  }

  while (WiFi.begin(SECRET_SSID, SECRET_PASS) != WL_CONNECTED) {
    Serial.println("WiFi connection failed, retrying...");
    delay(5000);
  }

  // Online again: keep this sketch if MCUboot installed it as a test.
  int err = ota_confirm();
  if (err < 0) {
    Serial.print("ota_confirm() failed: ");
    Serial.println(err);
  }

  Serial.print("Send 'u' to download ");
  Serial.println(path);
}

void loop() {
  // Download on request only: an update started from every setup() would
  // install itself again on every boot.
  if (Serial.read() != 'u' || !bootloaderCanUpdate()) {
    return;
  }

  Serial.print("Downloading ");
  Serial.println(path);
  long len = download();
  if (len < 0) {
    return;
  }

  Serial.print("Downloaded ");
  Serial.print(len);
  Serial.println(" bytes, rebooting to install the update");
  Serial.flush();
  delay(100); // let the host read the output before the reboot

  if (ota_ready() == 0) {
    ota_start();
  }
  Serial.println("Failed to mark the update as ready");
}
