#ifndef JONA_BUILD_H
#define JONA_BUILD_H

// JONA Inc's build of the TRMNL X firmware (PlatformIO env JONA_X, compiled with -D JONA_BUILD).
// Plan: JIOS register D647 to D651. Based on TRMNL firmware (GPL-3.0); this fork's source is public.
//
// Included at the end of config.h, so each setting here replaces TRMNL's. Kept in one file so that
// pulling a new TRMNL version into the fork touches as few of TRMNL's lines as possible.

// JONA's build number. The version the board reports keeps TRMNL's three numbers first ("1.8.20-j1"):
// JONA's board server reads the first three numbers to know which X behaviour to expect (1.8.19 and
// later ask the server on a tap). Nine characters at most: the status log keeps the version in char[10].
#define JONA_BUILD_NUMBER "j1"

#undef FW_VERSION_STRING
#define FW_VERSION_STRING                                                                                              \
  TOSTRING(FW_MAJOR_VERSION) "." TOSTRING(FW_MINOR_VERSION) "." TOSTRING(FW_PATCH_VERSION) "-" JONA_BUILD_NUMBER

// JONA's board server is the default: a JONA board needs no server address pasted at setup.
#undef API_BASE_URL
#define API_BASE_URL "https://jona-boards-cze6e.azurewebsites.net"

// The board's name on the home network (DHCP), e.g. "JONA-Board-ABC123".
#undef WIFI_CLIENT_HOSTNAME_PREFIX
#define WIFI_CLIENT_HOSTNAME_PREFIX "JONA-Board"

// The setup network's name and page are set in lib/wificaptive/src/WifiCaptive.h ("JONA-Board-XXXXXX").

// The owner's first name, sent by JONA's board server in /api/display as {"jona": {"name": "Don"}} and
// kept on the board, so the setup page can greet them while the board is offline. An empty name clears it;
// a server that sends no "jona" object leaves it as it is. Cleared by a reset, with the rest of "data".
#define PREFERENCES_JONA_NAME       "jona_name"
#define JONA_NAME_MAX_LENGTH        32

#endif // JONA_BUILD_H
