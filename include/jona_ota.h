#pragma once

// JONA's build (env JONA_X) only: signed updates and the boot guard (D647, D701, D703). See include/jona_build.h.
#ifdef JONA_BUILD

#include <Arduino.h>
#include <HTTPClient.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

/// @brief Hashes a firmware image as it is written and checks JONA's signature on it before the board
///        may switch to it. The public key is built in (include/jona_signing_key.h); the private key is
///        never on a board (D703). With no key built in, every update over Wi-Fi is refused.
class JonaOtaVerifier {
public:
  JonaOtaVerifier();
  ~JonaOtaVerifier();
  void update(const uint8_t *data, size_t len);
  /// @return true only when `signatureBase64` is JONA's ECDSA P-256 signature over the SHA-256 of what
  ///         was passed to update(). Call once, after the last byte.
  bool finish(const String &signatureBase64);
  const char *error() const { return _error; }

private:
  mbedtls_sha256_context _sha;
  const char *_error = "";
  bool _done = false;
};

/// @brief The signature JONA's server sent with this wake's firmware offer ("jona.firmware_signature"),
///        or "" when it sent none. Set from the /api/display answer by jonaApplyDisplayPayload().
const String &jonaFirmwareSignature(void);
void jonaSetFirmwareSignature(const String &signatureBase64);

/// @brief The HTTP path of an update: stream the image into Update, hashing it, then check the
///        signature before Update.end(). On any failure the update is aborted and the board stays on
///        the version it runs.
bool jonaStreamToUpdate(HTTPClient *https, size_t contentLength);

/// @brief The boot guard. jonaTrialStart() is called just before the board restarts into a new version;
///        jonaBootGuard() early in every wake counts the wakes the new version has had without a good
///        check-in, and after JONA_TRIAL_MAX_WAKES switches back to the version in the other slot and
///        restarts; jonaTrialPassed() is called after a good check-in and ends the trial.
///        A version installed by a firmware that starts no trial (TRMNL's own, or a USB flash) puts itself on
///        trial at its first wake on a set-up board (lib/trmnl/include/jona_trial.h), so the first JONA build
///        on a board is guarded too. It cannot catch a version that fails before jonaBootGuard() runs (that
///        needs USB), nor one that hangs without restarting.
void jonaTrialStart(const esp_partition_t *newPartition);
void jonaBootGuard(void);
void jonaTrialPassed(void);

#endif // JONA_BUILD
