#pragma once

// JONA's build (env JONA_X) only. See include/jona_build.h.
#ifdef JONA_BUILD

#include <Arduino.h>

/// @brief Keeps what JONA's board server sends for this board in /api/display's "jona" object.
///        Today that is the owner's first name, for the setup page's greeting. A server that sends no
///        "jona" object (TRMNL's, or JONA's before it sends one) leaves what the board has kept.
/// @param payload The /api/display answer, already parsed without error by parseResponse_apiDisplay.
void jonaApplyDisplayPayload(const String &payload);

#endif // JONA_BUILD
