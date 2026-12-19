#pragma once

// JONA's build (D701, D703): what the boot guard does at a wake, worked out from the settings it keeps and the
// slot it runs from. Free of the board's libraries so that test/test_jona_trial runs it natively; the guard
// itself (src/jona_ota.cpp, JONA_BUILD only) reads and writes the settings and acts on the answer.
//
// A new version is on trial until its first good check-in. The firmware that installs it records the trial
// (PREFERENCES_JONA_TRIAL = the slot's label, wakes = 0). TRMNL's own firmware and a USB flash record none, so a
// set-up board that runs a slot which has never checked in (PREFERENCES_JONA_SEEN is another slot, or absent)
// puts that version on trial itself. After maxWakes wakes without a check-in the board goes back to the other
// slot. A board that is not set up cannot check in, so its wakes count against nothing.

#include <stdint.h>
#include <string.h>

enum class JonaGuardAction : uint8_t {
  Nothing,  // no trial, and none to start
  EndTrial, // the trial recorded is for another slot than the running one (a USB flash, or already switched back)
  Count,    // on trial: this wake counted, still within the limit
  GoBack    // on trial: over the limit, switch back to the other slot
};

struct JonaGuardDecision {
  JonaGuardAction action;
  bool startTrial; // record a trial for the running slot first; its count starts at this wake
  uint8_t wakes;   // the count after this wake (Count and GoBack)
};

/// @param trial      PREFERENCES_JONA_TRIAL, "" when none is recorded
/// @param seen       PREFERENCES_JONA_SEEN, the slot whose version last checked in, "" when none has
/// @param running    the label of the slot the board runs from
/// @param setUp      whether the board has been set up (it has an API key), so that a check-in is possible
/// @param wakesSoFar PREFERENCES_JONA_TRIAL_WAKES
/// @param maxWakes   JONA_TRIAL_MAX_WAKES
inline JonaGuardDecision jonaGuardDecide(const char *trial, const char *seen, const char *running, bool setUp,
                                         uint8_t wakesSoFar, uint8_t maxWakes) {
  JonaGuardDecision d = {JonaGuardAction::Nothing, false, wakesSoFar};
  if (!running || running[0] == '\0') return d;
  const char *onTrial = trial ? trial : "";
  if (onTrial[0] == '\0') {
    if (!setUp) return d;
    if (seen && strcmp(seen, running) == 0) return d;
    d.startTrial = true;
    wakesSoFar = 0;
    onTrial = running;
  }
  if (strcmp(onTrial, running) != 0) {
    d.action = JonaGuardAction::EndTrial;
    return d;
  }
  d.wakes = wakesSoFar < 255 ? (uint8_t)(wakesSoFar + 1) : 255;
  d.action = d.wakes <= maxWakes ? JonaGuardAction::Count : JonaGuardAction::GoBack;
  return d;
}
