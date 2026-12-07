#pragma once

// JONA's build (env JONA_X) only. See include/jona_build.h.
#ifdef JONA_BUILD

#include <Arduino.h>
#include <api_types.h>
#include <display.h>

/// @brief Keeps what JONA's board server sends for this board in /api/display's "jona" object:
///        - "name": the owner's first name, for the setup page and JONA's own screens;
///        - "screens": {"id", "offline", "setup"}: the pictures the board shows when it can't reach
///          Wi-Fi (offline) and while its setup network is open (setup). They are fetched later in
///          the same wake, by jonaKeepScreensCurrent(), when "id" changes or a kept picture is missing.
///          An "id" over JONA_SCREENS_ID_MAX_LENGTH characters is refused.
///        It also notes the server they came from (see jonaForgetIfServerChanged()).
///        A server that sends no "jona" object (TRMNL's, or JONA's before it sends one) changes nothing.
/// @param payload The /api/display answer, already parsed without error by parseResponse_apiDisplay.
/// @param inputs  The request's inputs: the pictures are fetched from the same server, with the same ID.
void jonaApplyDisplayPayload(const String &payload, const ApiDisplayInputs &inputs);

/// @brief Fetches JONA's offline and setup pictures when the server has sent new ones this wake, and
///        keeps them in the file system. A picture must be a PNG the size of the panel that decodes in
///        full, from an address on the board's own server (same scheme and host). A failed fetch
///        keeps the old pictures and is tried again on later wakes, at most JONA_SCREENS_MAX_TRIES times.
void jonaKeepScreensCurrent(void);

/// @brief At each wake, once the file system is mounted: when the board's server is not the one the name and
///        pictures came from (after a reset, or a change of server), forgets the name and deletes the pictures.
void jonaForgetIfServerChanged(void);

/// @brief Deletes the kept pictures and forgets their id, so the server's next answer has them fetched again.
/// @param why For the log.
void jonaForgetScreens(const char *why);

/// @brief Whether a picture decodes in full: a PNG of at most 8 bits per channel, not interlaced, every row
///        decoded. Used before a picture is kept and before a kept one is shown (review F1).
/// @param noMemory Set to true when the decoder could not be made, which says nothing about the picture.
bool jonaPngDecodes(const uint8_t *data, int size, bool *noMemory = nullptr);

/// @brief Shows JONA's kept picture for this screen (offline for WIFI_FAILED, setup for WIFI_CONNECT).
///        A picture that does not decode is deleted, with its id, and JONA's text screen is drawn instead.
/// @return false when there is none to show, so the caller draws its own screen.
bool jonaShowKeptPicture(MSG message_type);

/// @brief JONA's loading screen, in place of TRMNL's logo, with the X's battery icon as TRMNL draws it.
void jonaShowLoadingScreen(void);

/// @brief True while jonaShowLoadingScreen() draws: display.cpp then adds the battery icon (review F6).
extern bool jonaLoadingScreen;

/// @brief Draws JONA's text version of a screen that would otherwise show TRMNL's name, logo or help
///        code, into the message buffer (the caller has begun the message screen and presents it after).
/// @return false for a screen JONA leaves as TRMNL drew it.
bool jonaDrawMessage(MSG message_type, const String &friendly_id, const char *fw_version, const String &message);

#endif // JONA_BUILD
