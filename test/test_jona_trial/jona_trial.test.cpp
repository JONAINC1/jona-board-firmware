// JONA's build: the boot guard's decision (lib/trmnl/include/jona_trial.h). The slots are app0 and app1
// (boards/trmnl_x_partitions.csv); the limit is JONA_TRIAL_MAX_WAKES, 6 on the board.
#include <jona_trial.h>
#include <unity.h>

static const uint8_t MAX_WAKES = 6;

// TRMNL's firmware installs the first JONA build and records no trial: the new version puts itself on trial
void test_first_jona_build_after_trmnls_goes_on_trial_by_itself(void) {
  JonaGuardDecision d = jonaGuardDecide("", "", "app1", true, 0, MAX_WAKES);
  TEST_ASSERT_TRUE(d.startTrial);
  TEST_ASSERT_EQUAL(JonaGuardAction::Count, d.action);
  TEST_ASSERT_EQUAL_UINT8(1, d.wakes);
}

// A set-up board flashed by USB with a build in the other slot: on trial too
void test_a_slot_that_never_checked_in_goes_on_trial(void) {
  JonaGuardDecision d = jonaGuardDecide("", "app0", "app1", true, 0, MAX_WAKES);
  TEST_ASSERT_TRUE(d.startTrial);
  TEST_ASSERT_EQUAL(JonaGuardAction::Count, d.action);
  TEST_ASSERT_EQUAL_UINT8(1, d.wakes);
}

// The version that last checked in runs again (an ordinary wake): nothing to do
void test_the_slot_that_checked_in_is_left_alone(void) {
  JonaGuardDecision d = jonaGuardDecide("", "app1", "app1", true, 0, MAX_WAKES);
  TEST_ASSERT_FALSE(d.startTrial);
  TEST_ASSERT_EQUAL(JonaGuardAction::Nothing, d.action);
}

// Before the board is set up no check-in is possible: the wakes of setting it up count against nothing
void test_a_board_not_set_up_starts_no_trial(void) {
  JonaGuardDecision d = jonaGuardDecide("", "", "app0", false, 0, MAX_WAKES);
  TEST_ASSERT_FALSE(d.startTrial);
  TEST_ASSERT_EQUAL(JonaGuardAction::Nothing, d.action);
}

// A trial recorded by the installing firmware: counted up to the limit, then back
void test_a_recorded_trial_counts_then_goes_back(void) {
  for (uint8_t sofar = 0; sofar < MAX_WAKES; sofar++) {
    JonaGuardDecision d = jonaGuardDecide("app1", "app0", "app1", true, sofar, MAX_WAKES);
    TEST_ASSERT_FALSE(d.startTrial);
    TEST_ASSERT_EQUAL(JonaGuardAction::Count, d.action);
    TEST_ASSERT_EQUAL_UINT8(sofar + 1, d.wakes);
  }
  JonaGuardDecision d = jonaGuardDecide("app1", "app0", "app1", true, MAX_WAKES, MAX_WAKES);
  TEST_ASSERT_FALSE(d.startTrial);
  TEST_ASSERT_EQUAL(JonaGuardAction::GoBack, d.action);
  TEST_ASSERT_EQUAL_UINT8(MAX_WAKES + 1, d.wakes);
}

// A self-started trial counts the same way: the first JONA build that never checks in goes back to TRMNL's
void test_a_self_started_trial_goes_back_after_the_limit(void) {
  uint8_t wakes = 0;
  JonaGuardDecision d = jonaGuardDecide("", "", "app1", true, wakes, MAX_WAKES);
  TEST_ASSERT_TRUE(d.startTrial);
  wakes = d.wakes;
  for (int i = 1; i < MAX_WAKES; i++) {
    d = jonaGuardDecide("app1", "", "app1", true, wakes, MAX_WAKES);
    TEST_ASSERT_FALSE(d.startTrial);
    TEST_ASSERT_EQUAL(JonaGuardAction::Count, d.action);
    wakes = d.wakes;
  }
  TEST_ASSERT_EQUAL_UINT8(MAX_WAKES, wakes);
  d = jonaGuardDecide("app1", "", "app1", true, wakes, MAX_WAKES);
  TEST_ASSERT_EQUAL(JonaGuardAction::GoBack, d.action);
}

// The trial is for another slot than the one running (a USB flash, or already switched back): it ends
void test_a_trial_for_another_slot_ends(void) {
  JonaGuardDecision d = jonaGuardDecide("app1", "", "app0", true, 3, MAX_WAKES);
  TEST_ASSERT_FALSE(d.startTrial);
  TEST_ASSERT_EQUAL(JonaGuardAction::EndTrial, d.action);
}

// A trial recorded before the board was set up still counts (the board was set up during it)
void test_a_recorded_trial_counts_even_before_setup(void) {
  JonaGuardDecision d = jonaGuardDecide("app0", "", "app0", false, 0, MAX_WAKES);
  TEST_ASSERT_EQUAL(JonaGuardAction::Count, d.action);
  TEST_ASSERT_EQUAL_UINT8(1, d.wakes);
}

// A count that could not be acted on keeps asking to go back; it never wraps round to counting again
void test_the_count_does_not_wrap(void) {
  JonaGuardDecision d = jonaGuardDecide("app1", "", "app1", true, 255, MAX_WAKES);
  TEST_ASSERT_EQUAL(JonaGuardAction::GoBack, d.action);
  TEST_ASSERT_EQUAL_UINT8(255, d.wakes);
}

void test_no_running_slot_means_nothing(void) {
  JonaGuardDecision d = jonaGuardDecide("app1", "", "", true, 0, MAX_WAKES);
  TEST_ASSERT_EQUAL(JonaGuardAction::Nothing, d.action);
  d = jonaGuardDecide("app1", "", nullptr, true, 0, MAX_WAKES);
  TEST_ASSERT_EQUAL(JonaGuardAction::Nothing, d.action);
}

void setUp(void) {}
void tearDown(void) {}

void process() {
  UNITY_BEGIN();
  RUN_TEST(test_first_jona_build_after_trmnls_goes_on_trial_by_itself);
  RUN_TEST(test_a_slot_that_never_checked_in_goes_on_trial);
  RUN_TEST(test_the_slot_that_checked_in_is_left_alone);
  RUN_TEST(test_a_board_not_set_up_starts_no_trial);
  RUN_TEST(test_a_recorded_trial_counts_then_goes_back);
  RUN_TEST(test_a_self_started_trial_goes_back_after_the_limit);
  RUN_TEST(test_a_trial_for_another_slot_ends);
  RUN_TEST(test_a_recorded_trial_counts_even_before_setup);
  RUN_TEST(test_the_count_does_not_wrap);
  RUN_TEST(test_no_running_slot_means_nothing);
  UNITY_END();
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  process();
  return 0;
}
