#ifndef JONA_BUILD_H
#define JONA_BUILD_H

// JONA Inc's build of the TRMNL X firmware (PlatformIO env JONA_X, compiled with -D JONA_BUILD).
// Plan: JIOS register D647 to D651. Based on TRMNL firmware (GPL-3.0); this fork's source is public.
//
// Included at the end of config.h, so each setting here replaces TRMNL's. Kept in one file so that
// pulling a new TRMNL version into the fork touches as few of TRMNL's lines as possible.
//
// TRMNL's files that JONA_BUILD changes, each in an #ifdef JONA_BUILD block (check them at each merge):
//   include/config.h                   includes this file
//   lib/wificaptive/src/WifiCaptive.h  the setup network's name, JONA's setup page, the name's key
//   lib/wificaptive/src/WebServer.cpp  serves JONA's setup page and gives it the owner's first name
//   src/api-client/display.cpp         keeps what JONA's server sends; sends the JONA-Setup-Network header
//   src/bl.cpp                         fetches JONA's offline and setup pictures; runs the boot guard;
//                                      forgets the name and pictures after a reset or a change of server
//   src/display.cpp                    the X's battery icon on JONA's loading screen
//   src/services/firmware_update.cpp   installs only a file signed by JONA; puts the new version on trial
//   src/message_screens.cpp            JONA's screens; no TRMNL logo or help codes
//   src/status_screens.cpp             JONA's loading screen
//   .clang-format-ignore               JONA's generated files
//   platformio.ini                     the JONA_X environment
//   .github/workflows/build.yml, format.yml   also run on JONA's branches (jona/**)
//   spec/spec/support/devices.rb       a Device for JONA_X (its simulator specs: spec/spec/jona/)
//   sdkconfigs/sdkconfig.JONA_X        a copy of sdkconfig.TRMNL_X; jona-build fails if they differ
// JONA's own code: include/jona_*.h, src/jona_*.cpp, lib/wificaptive/portal/jona/, scripts/jona/,
// lib/trmnl/include/jona_trial.h (the boot guard's decision, tested natively in test/test_jona_trial/).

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
#define WIFI_CLIENT_HOSTNAME_PREFIX    "JONA-Board"

// The setup network's name and page are set in lib/wificaptive/src/WifiCaptive.h ("JONA-Board-XXXXXX").

// The owner's first name, sent by JONA's board server in /api/display as {"jona": {"name": "Don"}} and
// kept on the board, so the setup page can greet them while the board is offline. An empty name clears it;
// a server that sends no "jona" object leaves it as it is. Cleared by a reset, with the rest of "data".
#define PREFERENCES_JONA_NAME          "jona_name"
#define JONA_NAME_MAX_LENGTH           32

// The pictures the board shows when it can't reach Wi-Fi and while its setup network is open, sent by
// JONA's board server in /api/display as {"jona": {"screens": {"id", "offline", "setup"}}} and kept in the
// file system. They live in a folder: filesystem_purge_old_file() deletes root files older than 24 hours
// but skips folders. An empty "id" withdraws them.
#define JONA_OFFLINE_PICTURE           "/jona/offline.png"
#define JONA_SETUP_PICTURE             "/jona/setup.png"
#define JONA_PICTURE_MAX_BYTES         400000
#define JONA_PICTURE_FS_MARGIN         65536
#define JONA_SCREENS_MAX_TRIES         3
#define JONA_SCREENS_ID_MAX_LENGTH     64 // a longer id is refused: the settings store is 20 KB, shared with Wi-Fi
#define PREFERENCES_JONA_SCREENS_ID    "jona_scr_id"
#define PREFERENCES_JONA_SCREENS_TRY   "jona_scr_tryh" // a hash of the id being fetched, not a second copy
#define PREFERENCES_JONA_SCREENS_TRIES "jona_scr_n"

// The server the name and the pictures came from. At each wake, a board whose server is no longer that one
// (after a reset, or a change of server on the setup page) forgets the name and deletes the pictures, so a
// board passed on never shows the last owner's name or pictures (review F2).
#define PREFERENCES_JONA_SERVER        "jona_srv"

// Signed updates and the boot guard (D701, D703): src/jona_ota.cpp. A new version is on trial until its first
// good check-in; if it has not checked in after JONA_TRIAL_MAX_WAKES wakes, the board goes back to the version in
// the other slot. The NVS keys are in the "data" namespace and cleared by a reset like the rest of it.
// PREFERENCES_JONA_SEEN is the slot whose version last checked in: a set-up board that boots a version from any
// other slot with no trial recorded (installed by TRMNL's firmware or by USB, which start none) puts it on trial
// itself, so the very first JONA build on a board is guarded too (review of 18 Dec 2026, finding 1).
#define JONA_TRIAL_MAX_WAKES           6
#define PREFERENCES_JONA_TRIAL         "jona_trial"
#define PREFERENCES_JONA_TRIAL_WAKES   "jona_trial_n"
#define PREFERENCES_JONA_SEEN          "jona_seen"

#endif // JONA_BUILD_H
