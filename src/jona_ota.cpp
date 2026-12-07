// JONA's build (env JONA_X) only: signed updates and the boot guard (D647, D701, D703). See include/jona_ota.h.
#ifdef JONA_BUILD

#include <Update.h>
#include <algorithm>
#include <config.h>
#include <esp_ota_ops.h>
#include <globals.h>
#include <jona_ota.h>
#include <jona_signing_key.h>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <trmnl_log.h>

namespace {
  String signatureThisWake;

  constexpr size_t CHUNK = 4096;
  constexpr uint32_t STREAM_IDLE_MS = 20000;
} // namespace

// ------------------------------------------------------------------ the signature
JonaOtaVerifier::JonaOtaVerifier() {
  mbedtls_sha256_init(&_sha);
  mbedtls_sha256_starts(&_sha, 0);
}

JonaOtaVerifier::~JonaOtaVerifier() { mbedtls_sha256_free(&_sha); }

void JonaOtaVerifier::update(const uint8_t *data, size_t len) {
  if (!_done && len > 0) mbedtls_sha256_update(&_sha, data, len);
}

bool JonaOtaVerifier::finish(const String &signatureBase64) {
  if (_done) {
    _error = "checked twice";
    return false;
  }
  _done = true;
  uint8_t hash[32];
  mbedtls_sha256_finish(&_sha, hash);

  const char *pem = JONA_SIGNING_PUBLIC_KEY_PEM;
  if (pem[0] == '\0') {
    _error = "no signing key is built into this firmware";
    return false;
  }
  if (signatureBase64.length() == 0 || signatureBase64.length() > 200) {
    _error = "the server sent no usable signature";
    return false;
  }
  uint8_t sig[150];
  size_t sigLen = 0;
  if (mbedtls_base64_decode(sig, sizeof(sig), &sigLen, (const uint8_t *)signatureBase64.c_str(),
                            signatureBase64.length()) != 0 ||
      sigLen == 0) {
    _error = "the signature is not base64";
    return false;
  }

  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int ret = mbedtls_pk_parse_public_key(&pk, (const uint8_t *)pem, strlen(pem) + 1);
  if (ret != 0) {
    mbedtls_pk_free(&pk);
    _error = "the built-in signing key could not be read";
    return false;
  }
  ret = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, sizeof(hash), sig, sigLen);
  mbedtls_pk_free(&pk);
  if (ret != 0) {
    _error = "the signature does not match this file";
    return false;
  }
  return true;
}

const String &jonaFirmwareSignature(void) { return signatureThisWake; }

void jonaSetFirmwareSignature(const String &signatureBase64) { signatureThisWake = signatureBase64; }

// ------------------------------------------------------------------ the HTTP path of an update
bool jonaStreamToUpdate(HTTPClient *https, size_t contentLength) {
  if (contentLength == 0) {
    Log_fatal("JONA: the firmware file's size is unknown; not installed");
    return false;
  }
  if (!Update.begin(contentLength)) {
    Log_fatal("JONA: Update.begin failed");
    return false;
  }
  JonaOtaVerifier verifier;
  auto &stream = https->getStream();
  uint8_t *buf = (uint8_t *)malloc(CHUNK);
  if (!buf) {
    free(buf);
    Update.abort();
    Log_fatal("JONA: no memory for the firmware download");
    return false;
  }
  size_t written = 0;
  uint32_t lastData = millis();
  while (written < contentLength && https->connected()) {
    int ready = stream.available();
    if (ready <= 0) {
      if (millis() - lastData > STREAM_IDLE_MS) break;
      delay(5);
      continue;
    }
    size_t want = std::min(std::min((size_t)ready, CHUNK), contentLength - written);
    int got = stream.readBytes(buf, want);
    if (got <= 0) break;
    if (Update.write(buf, got) != (size_t)got) break;
    verifier.update(buf, got);
    written += got;
    lastData = millis();
  }
  free(buf);
  if (written != contentLength) {
    Update.abort();
    Log_fatal("JONA: firmware download stopped at %u of %u bytes", (unsigned)written, (unsigned)contentLength);
    return false;
  }
  if (!verifier.finish(jonaFirmwareSignature())) {
    Update.abort();
    Log_fatal("JONA: firmware not installed: %s", verifier.error());
    return false;
  }
  if (!Update.end(true)) {
    Log_fatal("JONA: Update.end failed");
    return false;
  }
  return true;
}

// ------------------------------------------------------------------ the boot guard
void jonaTrialStart(const esp_partition_t *newPartition) {
  if (!newPartition) return;
  preferences.putString(PREFERENCES_JONA_TRIAL, newPartition->label);
  preferences.putUChar(PREFERENCES_JONA_TRIAL_WAKES, 0);
  Log_info("JONA: trial of the new version in %s begins", newPartition->label);
}

void jonaTrialPassed(void) {
  if (preferences.getString(PREFERENCES_JONA_TRIAL, "").length() == 0) return;
  preferences.remove(PREFERENCES_JONA_TRIAL);
  preferences.remove(PREFERENCES_JONA_TRIAL_WAKES);
  Log_info("JONA: the new version checked in; its trial is over");
}

void jonaBootGuard(void) {
  String trial = preferences.getString(PREFERENCES_JONA_TRIAL, "");
  if (trial.length() == 0) return;
  const esp_partition_t *running = esp_ota_get_running_partition();
  if (!running || trial != running->label) {
    // Running something else than the version on trial (a USB flash, or already switched back): no trial
    jonaTrialPassed();
    return;
  }
  uint8_t wakes = preferences.getUChar(PREFERENCES_JONA_TRIAL_WAKES, 0) + 1;
  preferences.putUChar(PREFERENCES_JONA_TRIAL_WAKES, wakes);
  if (wakes <= JONA_TRIAL_MAX_WAKES) {
    Log_info("JONA: new version on trial, wake %u of %u", (unsigned)wakes, (unsigned)JONA_TRIAL_MAX_WAKES);
    return;
  }
  const esp_partition_t *previous = esp_ota_get_next_update_partition(nullptr);
  esp_app_desc_t desc;
  if (!previous || esp_ota_get_partition_description(previous, &desc) != ESP_OK) {
    Log_error("JONA: the new version never checked in, and there is no earlier version to go back to");
    jonaTrialPassed();
    return;
  }
  Log_error("JONA: the new version never checked in after %u wakes; going back to %s (%s)", (unsigned)wakes,
            previous->label, desc.version);
  preferences.remove(PREFERENCES_JONA_TRIAL);
  preferences.remove(PREFERENCES_JONA_TRIAL_WAKES);
  if (esp_ota_set_boot_partition(previous) == ESP_OK) {
    delay(200);
    esp_restart();
  }
}

#endif // JONA_BUILD
