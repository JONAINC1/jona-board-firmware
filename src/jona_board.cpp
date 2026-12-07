// JONA's build (env JONA_X) only. See include/jona_build.h.
#ifdef JONA_BUILD

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <api-client/request_headers.h>
#include <config.h>
#include <display.h>
#include <filesystem.h>
#include <globals.h>
#include <jona_board.h>
#include <jona_ota.h>
#include <services/http_retry_request.h>
#include <trmnl_log.h>

namespace {
  // Set by jonaApplyDisplayPayload() when the server's pictures differ from the kept ones; used later in the
  // same wake by jonaKeepScreensCurrent(). Not kept across sleep: the next /api/display sends them again.
  String pendingId;
  String pendingOffline;
  String pendingSetup;
  bool pendingClear = false;
  String pendingBaseUrl;
  HttpHeaderList pendingHeaders;

  void keepName(JsonVariantConst jona) {
    if (!jona["name"].is<const char *>()) return;
    String name = jona["name"].as<String>();
    name.trim();
    if (name.length() > JONA_NAME_MAX_LENGTH) name = name.substring(0, JONA_NAME_MAX_LENGTH);
    // Written only when it changes, to spare the flash.
    if (name != preferences.getString(PREFERENCES_JONA_NAME, "")) {
      preferences.putString(PREFERENCES_JONA_NAME, name);
      Log_info("JONA: greeting name %s", name.length() > 0 ? "updated" : "cleared"); // the name itself is not logged
    }
  }

  void noteScreens(JsonVariantConst jona, const ApiDisplayInputs &inputs) {
    JsonVariantConst screens = jona["screens"];
    if (screens.isNull()) return;
    String id = screens["id"] | "";
    String kept = preferences.getString(PREFERENCES_JONA_SCREENS_ID, "");
    if (id.isEmpty()) {
      pendingClear = !kept.isEmpty(); // the server has withdrawn the pictures
      return;
    }
    if (id == kept) return;
    pendingId = id;
    pendingOffline = screens["offline"] | "";
    pendingSetup = screens["setup"] | "";
    pendingBaseUrl = inputs.baseUrl;
    pendingHeaders = buildImageHeaders(inputs); // ID and Access-Token, sent only to the API server
  }

  // A PNG the size of the panel: the IHDR chunk follows the 8-byte signature
  bool isPanelPng(const uint8_t *data, uint32_t size) {
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    if (size < 24 || memcmp(data, signature, 8) != 0 || memcmp(data + 12, "IHDR", 4) != 0) return false;
    uint32_t w = ((uint32_t)data[16] << 24) | ((uint32_t)data[17] << 16) | ((uint32_t)data[18] << 8) | data[19];
    uint32_t h = ((uint32_t)data[20] << 24) | ((uint32_t)data[21] << 16) | ((uint32_t)data[22] << 8) | data[23];
    return w == display_width() && h == display_height();
  }

  // Fetches one picture into a temporary file; the caller renames it into place once both are in
  bool fetchPicture(const String &url, const char *tempPath) {
    if (url.isEmpty()) return true; // the server sends no such picture
    if (!url.startsWith(pendingBaseUrl)) {
      Log_error("JONA: picture not on the board's server; not fetched");
      return false;
    }
    HttpRetryRequestConfig config;
    config.url = url;
    config.apiBaseUrl = pendingBaseUrl;
    config.headers = pendingHeaders;
    HttpRetryRequest request(config);
    if (request.execute() != HTTPS_NO_ERR) {
      Log_error("JONA: picture fetch failed: %s", request.errorDetail().c_str());
      return false;
    }
    if (request.bodySize() > JONA_PICTURE_MAX_BYTES || !isPanelPng(request.body(), request.bodySize())) {
      Log_error("JONA: picture is not a PNG of the panel's size, or is over %d bytes", JONA_PICTURE_MAX_BYTES);
      return false;
    }
    // filesystem_write_to_file() erases the whole file system when a write runs out of room, so make sure
    // there is room first, with a margin, rather than risk the kept pages.
    size_t freeBytes = LittleFS.totalBytes() - LittleFS.usedBytes();
    if (freeBytes < request.bodySize() + JONA_PICTURE_FS_MARGIN) {
      Log_error("JONA: not enough room for the picture (%u free)", (unsigned)freeBytes);
      return false;
    }
    return filesystem_write_to_file(tempPath, request.body(), request.bodySize()) == request.bodySize();
  }

  bool placePicture(const String &url, const char *tempPath, const char *path) {
    if (url.isEmpty()) return filesystem_file_delete(path);
    filesystem_file_delete(path); // LittleFS renames onto a free name
    return filesystem_file_rename(tempPath, path);
  }
} // namespace

void jonaApplyDisplayPayload(const String &payload, const ApiDisplayInputs &inputs) {
  jonaTrialPassed(); // a good check-in: a new version on trial has proved itself

  JsonDocument filter;
  filter["jona"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, payload, DeserializationOption::Filter(filter))) return;

  JsonVariantConst jona = doc["jona"];
  if (jona.isNull()) return; // nothing from JONA's server: keep what the board has
  // The signature of this wake's firmware offer (D703); checked before the board switches to the new file
  jonaSetFirmwareSignature(jona["firmware_signature"] | "");
  keepName(jona);
  noteScreens(jona, inputs);
}

void jonaKeepScreensCurrent(void) {
  if (pendingClear) {
    pendingClear = false;
    filesystem_file_delete(JONA_OFFLINE_PICTURE);
    filesystem_file_delete(JONA_SETUP_PICTURE);
    preferences.remove(PREFERENCES_JONA_SCREENS_ID);
    Log_info("JONA: offline and setup pictures withdrawn by the server");
    return;
  }
  if (pendingId.isEmpty()) return;

  // At most JONA_SCREENS_MAX_TRIES fetches per id, counted in NVS, so a broken link is not fetched every wake
  String id = pendingId;
  pendingId = "";
  uint8_t tries = 0;
  if (preferences.getString(PREFERENCES_JONA_SCREENS_TRY_ID, "") == id) {
    tries = preferences.getUChar(PREFERENCES_JONA_SCREENS_TRIES, 0);
  } else {
    preferences.putString(PREFERENCES_JONA_SCREENS_TRY_ID, id);
  }
  if (tries >= JONA_SCREENS_MAX_TRIES) return;
  preferences.putUChar(PREFERENCES_JONA_SCREENS_TRIES, tries + 1);

  // Both pictures are fetched before either replaces a kept one, so the board never keeps a mixed pair
  bool fetched =
    fetchPicture(pendingOffline, JONA_OFFLINE_PICTURE ".tmp") && fetchPicture(pendingSetup, JONA_SETUP_PICTURE ".tmp");
  if (fetched && placePicture(pendingOffline, JONA_OFFLINE_PICTURE ".tmp", JONA_OFFLINE_PICTURE) &&
      placePicture(pendingSetup, JONA_SETUP_PICTURE ".tmp", JONA_SETUP_PICTURE)) {
    preferences.putString(PREFERENCES_JONA_SCREENS_ID, id);
    Log_info("JONA: offline and setup pictures kept");
  } else {
    filesystem_file_delete(JONA_OFFLINE_PICTURE ".tmp");
    filesystem_file_delete(JONA_SETUP_PICTURE ".tmp");
    Log_error("JONA: pictures not kept (try %u of %u)", (unsigned)(tries + 1), (unsigned)JONA_SCREENS_MAX_TRIES);
  }
}

#endif // JONA_BUILD
