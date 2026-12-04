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
///          the same wake, by jonaKeepScreensCurrent(), and only when "id" changes.
///        A server that sends no "jona" object (TRMNL's, or JONA's before it sends one) changes nothing.
/// @param payload The /api/display answer, already parsed without error by parseResponse_apiDisplay.
/// @param inputs  The request's inputs: the pictures are fetched from the same server, with the same ID.
void jonaApplyDisplayPayload(const String &payload, const ApiDisplayInputs &inputs);

/// @brief Fetches JONA's offline and setup pictures when the server has sent new ones this wake, and
///        keeps them in the file system. A picture must be a PNG the size of the panel. A failed fetch
///        keeps the old pictures and is tried again on later wakes, at most JONA_SCREENS_MAX_TRIES times.
void jonaKeepScreensCurrent(void);

/// @brief Shows JONA's kept picture for this screen (offline for WIFI_FAILED, setup for WIFI_CONNECT).
/// @return false when there is none, so the caller draws its own screen.
bool jonaShowKeptPicture(MSG message_type);

/// @brief Draws JONA's text version of a screen that would otherwise show TRMNL's name, logo or help
///        code, into the message buffer (the caller has begun the message screen and presents it after).
/// @return false for a screen JONA leaves as TRMNL drew it.
bool jonaDrawMessage(MSG message_type, const String &friendly_id, const char *fw_version, const String &message);

#endif // JONA_BUILD
