// JONA's build (env JONA_X) only. See include/jona_build.h.
#ifdef JONA_BUILD

#include <ArduinoJson.h>
#include <config.h>
#include <globals.h>
#include <jona_board.h>
#include <trmnl_log.h>

void jonaApplyDisplayPayload(const String &payload) {
  JsonDocument filter;
  filter["jona"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, payload, DeserializationOption::Filter(filter))) return;

  JsonVariantConst jona = doc["jona"];
  if (jona.isNull()) return; // nothing from JONA's server: keep what the board has

  if (jona["name"].is<const char *>()) {
    String name = jona["name"].as<String>();
    name.trim();
    if (name.length() > JONA_NAME_MAX_LENGTH) name = name.substring(0, JONA_NAME_MAX_LENGTH);
    // Written only when it changes, to spare the flash.
    if (name != preferences.getString(PREFERENCES_JONA_NAME, "")) {
      preferences.putString(PREFERENCES_JONA_NAME, name);
      Log_info("JONA: greeting name %s", name.length() > 0 ? "updated" : "cleared"); // the name itself is not logged
    }
  }
}

#endif // JONA_BUILD
