// JONA's build (env JONA_X) only: JONA's screens in place of TRMNL's. See include/jona_build.h.
#ifdef JONA_BUILD

#include <config.h>
#include <display_internal.h>
#include <filesystem.h>
#include <fonts.h>
#include <globals.h>
#include <jona_board.h>
#include <trmnl_log.h>

#include "displayed_image.h"
#include "jona_images.h"

namespace {
  // Rows on the X's 1872 x 1404 panel: the heading, then the message lines
  constexpr int HEADING_BASELINE = 420;
  constexpr int FIRST_LINE_BASELINE = 540;
  constexpr int LINE_SPACING = 70;

  void centered(const String &text, int baseline) {
    BB_RECT rect;
    bbep.setCursor(0, baseline);
    bbep.getStringBox(text.c_str(), &rect);
    bbep.drawString(text.c_str(), (bbep.width() - rect.w) / 2, baseline);
  }

  // "JONA" as a heading, then up to five lines, and the firmware version in the top left corner
  void page(const String lines[], int count, const char *fw_version) {
    bbep.fillScreen(BBEP_WHITE);
    bbep.setTextColor(BBEP_BLACK, BBEP_WHITE);
    bbep.setFont(Roboto_Black_24);
    centered("JONA", HEADING_BASELINE);
    bbep.setFont(Inter_18);
    for (int i = 0; i < count; i++) {
      if (lines[i].length() > 0) centered(lines[i], FIRST_LINE_BASELINE + i * LINE_SPACING);
    }
    if (fw_version && fw_version[0] != '\0') {
      bbep.drawString((String("JONA board firmware ") + fw_version).c_str(), 40, 80);
    }
  }

  String ownerName() { return preferences.getString(PREFERENCES_JONA_NAME, ""); }
} // namespace

bool jonaLoadingScreen = false;

void jonaShowLoadingScreen(void) {
  jonaLoadingScreen = true;
  display_show_image(const_cast<uint8_t *>(jona_loading_png), jona_loading_png_len, false, true);
  jonaLoadingScreen = false;
}

bool jonaShowKeptPicture(MSG message_type) {
  const char *path = nullptr;
  if (message_type == WIFI_FAILED) path = JONA_OFFLINE_PICTURE;
  if (message_type == WIFI_CONNECT) path = JONA_SETUP_PICTURE;
  if (!path) return false;
  // Only pictures the board's own server sent, and only while their id is kept: a reset removes the id and a
  // change of server the record of the server (jonaForgetIfServerChanged() deletes the files at the next wake)
  if (preferences.getString(PREFERENCES_JONA_SCREENS_ID, "").isEmpty() ||
      preferences.getString(PREFERENCES_JONA_SERVER, "") != preferences.getString(PREFERENCES_API_URL, API_BASE_URL)) {
    return false;
  }
  if (!filesystem_file_exists(path)) return false;

  int size = 0;
  uint8_t *picture = display_read_file(path, &size);
  if (!picture || size <= 0) {
    free(picture);
    return false;
  }
  // display_show_image() says nothing when it cannot draw, and would leave the last screen up: check first, and
  // draw JONA's text screen instead of a picture that does not decode (review F1)
  bool noMemory = false;
  if (!jonaPngDecodes(picture, size, &noMemory)) {
    free(picture);
    if (!noMemory) jonaForgetScreens("a kept picture did not decode");
    return false;
  }
  Log_info("JONA: showing the kept picture %s", path);
  DisplayedImage::cover(); // the next wake redraws the screen the picture replaces
  need_to_refresh_display = 1;
  display_show_image(picture, size, true);
  free(picture);
  return true;
}

bool jonaDrawMessage(MSG message_type, const String &friendly_id, const char *fw_version, const String &message) {
  String name = ownerName();
  switch (message_type) {
  case NONE: // the board with no Wi-Fi saved yet, before its setup network opens
    page(nullptr, 0, nullptr);
    return true;
  case WIFI_CONNECT: {
    // `message` is the board's setup network, "JONA-Board-XXXXXX"; 4.3.2.1 is its setup page (WifiCaptive.cpp)
    String lines[] = {
        name.length() > 0 ? "Hi " + name + ", let's get your board on Wi-Fi."
                          : String("Let's get your board on Wi-Fi."),
        "On your phone, join the Wi-Fi network", message.length() > 0 ? "\"" + message + "\"" : String("JONA-Board"),
        "A page opens: choose your Wi-Fi and type its password.",
        "If no page opens, go to 4.3.2.1 in the phone's browser."};
    page(lines, 5, fw_version);
    return true;
  }
  case WIFI_FAILED: {
    String lines[] = {
        name.length() > 0 ? name + ", your board can't reach Wi-Fi." : String("Your board can't reach Wi-Fi."),
        "It keeps trying, and comes back by itself when the Wi-Fi does.",
        "To choose another Wi-Fi, tap the middle of the touch bar,",
        "then Settings, Wi-Fi & Settings, Open Wi-Fi & Settings."};
    page(lines, 4, FW_VERSION_STRING);
    return true;
  }
  case WIFI_INTERNAL_ERROR: {
    String lines[] = {
        "Wi-Fi is connected, but the board can't reach JONA's server.", "It will try again at its next refresh."};
    page(lines, 2, nullptr);
    return true;
  }
  case API_SIZE_ERROR: {
    String lines[] = {
        "Wi-Fi is connected, but the page from JONA's server was malformed.", "It will try again at its next refresh."};
    page(lines, 2, nullptr);
    return true;
  }
  case SHIPPING_MODE: {
    String lines[] = {"Welcome to your JONA board.", "Attach the dock and a USB-C cable to get started."};
    page(lines, 2, nullptr);
    return true;
  }
  case FRIENDLY_ID: {
    String lines[] = {
        "This board is not set up with JONA yet.", friendly_id.length() > 0 ? "Board ID " + friendly_id : String("")};
    page(lines, 2, nullptr);
    return true;
  }
  default:
    return false; // drawn as TRMNL draws it, without TRMNL's logo
  }
}

#endif // JONA_BUILD
