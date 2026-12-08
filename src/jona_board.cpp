// JONA's build (env JONA_X) only. See include/jona_build.h.
#ifdef JONA_BUILD

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <PNGdec.h>
#include <WifiCaptive.h>
#include <api-client/request_headers.h>
#include <config.h>
#include <display.h>
#include <filesystem.h>
#include <globals.h>
#include <jona_board.h>
#include <jona_ota.h>
#include <new>
#include <services/http_retry_request.h>
#include <trmnl_log.h>

namespace {
  constexpr bool sameText(const char *a, const char *b) { return *a == *b && (*a == '\0' || sameText(a + 1, b + 1)); }
} // namespace

// The setup page reads the name under WifiCaptive.h's key; the board writes it under jona_build.h's (review N4)
static_assert(sameText(JONA_NAME_KEY, PREFERENCES_JONA_NAME), "JONA_NAME_KEY and PREFERENCES_JONA_NAME differ");
// TRMNL's status log keeps the version in char[10] (review N5)
static_assert(sizeof(FW_VERSION_STRING) <= sizeof(DeviceStatusStamp::current_fw_version),
              "FW_VERSION_STRING is too long for the status log: shorten JONA_BUILD_NUMBER");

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

  bool picturesOnBoard() {
    return filesystem_file_exists(JONA_OFFLINE_PICTURE) || filesystem_file_exists(JONA_SETUP_PICTURE);
  }

  // The server the name and pictures come from; jonaForgetIfServerChanged() compares it at each wake
  void noteServer(const ApiDisplayInputs &inputs) {
    if (preferences.getString(PREFERENCES_JONA_SERVER, "") != inputs.baseUrl) {
      preferences.putString(PREFERENCES_JONA_SERVER, inputs.baseUrl);
    }
  }

  void noteScreens(JsonVariantConst jona, const ApiDisplayInputs &inputs) {
    JsonVariantConst screens = jona["screens"];
    if (screens.isNull()) return;
    if (!screens["id"].is<const char *>()) { // a number, say, neither withdraws nor replaces them (review N3)
      Log_error("JONA: pictures' id is not text; ignored");
      return;
    }
    String id = screens["id"].as<String>();
    String kept = preferences.getString(PREFERENCES_JONA_SCREENS_ID, "");
    if (id.isEmpty()) {
      // The server has withdrawn the pictures: delete them whether or not an id is kept (review F2)
      pendingClear = !kept.isEmpty() || picturesOnBoard();
      return;
    }
    if (id.length() > JONA_SCREENS_ID_MAX_LENGTH) {
      Log_error("JONA: pictures' id over %d characters; not kept", JONA_SCREENS_ID_MAX_LENGTH);
      return;
    }
    String offline = screens["offline"] | "";
    String setup = screens["setup"] | "";
    if (id == kept) {
      // Unchanged, unless the file system lost a picture since (TRMNL formats it when a write comes up short,
      // or when it fails to mount): then fetch them again (review F5)
      bool lost = (!offline.isEmpty() && !filesystem_file_exists(JONA_OFFLINE_PICTURE)) ||
                  (!setup.isEmpty() && !filesystem_file_exists(JONA_SETUP_PICTURE));
      if (!lost) return;
      Log_info("JONA: a kept picture is missing; fetching them again");
    }
    pendingId = id;
    pendingOffline = offline;
    pendingSetup = setup;
    pendingBaseUrl = inputs.baseUrl;
    pendingHeaders = buildImageHeaders(inputs); // ID and Access-Token, sent only to the API server
  }

  // FNV-1a: the try counter keeps a 32-bit hash of the id it counts for, not a second copy of the id
  uint32_t idHash(const String &id) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < id.length(); i++) {
      hash ^= (uint8_t)id[i];
      hash *= 16777619u;
    }
    return hash;
  }

  // jonaPngDecodes() counts the rows the decoder hands over, and keeps none of them
  int decodedRows = 0;
  int countRow(PNGDRAW *) {
    decodedRows++;
    return 1;
  }

  // The picture's address must be on the board's server: the same scheme and host, then a path (review F4).
  // A plain prefix would let "https://<server>.example.org/..." or "https://<server>@example.org/..." through.
  // A scheme and a host read the same in any case, and the server spells its own address in lower case, so a
  // server address typed at setup with a capital letter still matches.
  bool onBoardServer(const String &url) {
    String base = pendingBaseUrl;
    while (base.endsWith("/"))
      base.remove(base.length() - 1);
    if (base.isEmpty()) return false;
    base += "/";
    return url.length() > base.length() && url.substring(0, base.length()).equalsIgnoreCase(base);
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
    if (!onBoardServer(url)) {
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
    // Decoded in full before it is kept, so the setup screen, which is drawn before the setup network opens,
    // never meets a picture the decoder refuses (review F1)
    if (!jonaPngDecodes(request.body(), (int)request.bodySize())) {
      Log_error("JONA: picture does not decode; not kept");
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
  noteServer(inputs);
  keepName(jona);
  noteScreens(jona, inputs);
}

void jonaForgetIfServerChanged(void) {
  String from = preferences.getString(PREFERENCES_JONA_SERVER, "");
  if (!from.isEmpty() && from == preferences.getString(PREFERENCES_API_URL, API_BASE_URL)) return;
  // Not the server the name and pictures came from, or no record of one (a reset clears the settings store
  // but not the file system): forget both
  bool any = !from.isEmpty() || preferences.isKey(PREFERENCES_JONA_NAME) ||
             preferences.isKey(PREFERENCES_JONA_SCREENS_ID) || picturesOnBoard();
  if (!any) return;
  preferences.remove(PREFERENCES_JONA_SERVER);
  preferences.remove(PREFERENCES_JONA_NAME);
  preferences.remove(PREFERENCES_JONA_SCREENS_TRY);
  preferences.remove(PREFERENCES_JONA_SCREENS_TRIES);
  jonaForgetScreens("a reset, or a change of server");
}

void jonaForgetScreens(const char *why) {
  filesystem_file_delete(JONA_OFFLINE_PICTURE);
  filesystem_file_delete(JONA_SETUP_PICTURE);
  preferences.remove(PREFERENCES_JONA_SCREENS_ID);
  Log_info("JONA: offline and setup pictures deleted (%s)", why);
}

bool jonaPngDecodes(const uint8_t *data, int size, bool *noMemory) {
  if (noMemory) *noMemory = false;
  // IHDR follows the 8-byte signature: bit depth at byte 24, interlace method at byte 28
  if (size < 33 || data[24] > 8 || data[28] != 0) return false;
  PNG *png = new (std::nothrow) PNG(); // about 49 KB
  if (!png) {
    if (noMemory) *noMemory = true;
    Log_error("JONA: no memory to check a picture");
    return false;
  }
  decodedRows = 0;
  bool ok = png->openRAM(const_cast<uint8_t *>(data), size, countRow) == PNG_SUCCESS;
  if (ok) {
    int height = png->getHeight();
    ok = png->decode(nullptr, 0) == PNG_SUCCESS && decodedRows == height;
  }
  png->close();
  delete png;
  return ok;
}

void jonaKeepScreensCurrent(void) {
  if (pendingClear) {
    pendingClear = false;
    jonaForgetScreens("withdrawn by the server");
    return;
  }
  if (pendingId.isEmpty()) return;

  // At most JONA_SCREENS_MAX_TRIES fetches per id, counted in NVS, so a broken link is not fetched every wake.
  // A lost picture is fetched again under the same count.
  String id = pendingId;
  pendingId = "";
  uint8_t tries = 0;
  uint32_t hash = idHash(id);
  if (preferences.isKey(PREFERENCES_JONA_SCREENS_TRY) && preferences.getUInt(PREFERENCES_JONA_SCREENS_TRY, 0) == hash) {
    tries = preferences.getUChar(PREFERENCES_JONA_SCREENS_TRIES, 0);
  } else {
    preferences.putUInt(PREFERENCES_JONA_SCREENS_TRY, hash);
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
