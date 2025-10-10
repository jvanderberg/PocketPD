#include <unity.h>
#include "AppState.h"
#include "Action.h"
#include "StateReducer.h"
#include "ViewManager.h"
#include "MockU8G2.h"

/**
 * @brief Integration test harness
 *
 * Mimics the real dispatch() function by:
 * 1. Reducing state with action
 * 2. Auto-rendering if state changed
 *
 * Captures rendered output in MockU8G2 for assertions.
 */
class TestHarness {
private:
    AppState state;
    MockU8G2 display;
    ViewManager<MockU8G2> viewManager;

public:
    TestHarness() {
        // Initialize with default state
        state.currentState = State::BOOT;
        state.targetVoltage = 5000;
        state.targetCurrent = 1000;
        state.outputEnabled = false;
        state.supply_mode = MODE_CV;
        state.supply_adjust_mode = VOLTAGE_ADJUST;
        state.output_display_mode = OUTPUT_NORMAL;
        state.version = 0;
        state.numMenuItems = 0;
        state.menuPosition = 0;

        // Render initial state
        viewManager.render(state, display);
    }

    /**
     * @brief Dispatch an action (like real dispatch() function)
     *
     * Automatically renders if state changed, matching production behavior.
     */
    void dispatch(const Action& action) {
        AppState prev = state;
        state = reduce(state, action);

        // Auto-render if state changed (like real dispatch)
        if (state.dirty(prev)) {
            viewManager.render(state, display);
        }
    }

    /**
     * @brief Get current state for assertions
     */
    const AppState& getState() const { return state; }

    /**
     * @brief Get display output for assertions
     */
    const MockU8G2& getDisplay() const { return display; }

    /**
     * @brief Clear display for next test
     */
    void clearDisplay() { display.clearBuffer(); }

    /**
     * @brief Helper to set up a realistic NORMAL_PPS state with menu loaded
     */
    void setupNormalPPSState() {
        // Load menu items first
        MenuItem items[2];
        items[0].isPPS = false;
        items[0].voltage_mv = 5000;
        items[0].maxCurrent_ma = 3000;
        items[0].pdoIndex = 0;

        items[1].isPPS = true;
        items[1].voltage_mv = 3300;
        items[1].maxVoltage_mv = 21000;
        items[1].maxCurrent_ma = 5000;
        items[1].pdoIndex = 1;

        Action loadMenu = Action::menuItemsLoaded(items, 2, false);
        dispatch(loadMenu);

        // Transition through boot sequence
        Action bootTimeout = Action::stateTimeout(3000);
        dispatch(bootTimeout);
        // Now in OBTAIN

        // Rotate encoder to enter menu
        Action openMenu = Action::encoderRotated(1);
        dispatch(openMenu);
        // Now in MENU

        // Move to PPS item (position 1)
        Action moveDown = Action::encoderRotated(-1);
        dispatch(moveDown);

        // Select PPS item
        Action selectPPS = Action::encoderButtonLongPressed();
        dispatch(selectPPS);
        // Now in NORMAL_PPS
    }
};

// ===== Integration Tests =====

/**
 * Test boot sequence: BOOT → OBTAIN → skip to NORMAL
 */
void test_boot_sequence() {
    TestHarness harness;

    // Initial state should be BOOT
    TEST_ASSERT_EQUAL(State::BOOT, harness.getState().currentState);
    TEST_ASSERT_TRUE(harness.getDisplay().contains("[BITMAP]")); // Logo bitmap

    // After 3000ms timeout, transition to OBTAIN
    Action bootTimeout = Action::stateTimeout(3000);
    harness.dispatch(bootTimeout);

    TEST_ASSERT_EQUAL(State::OBTAIN, harness.getState().currentState);

    // User presses output button to skip to normal mode
    Action skipToNormal = Action::outputButtonPressed();
    harness.dispatch(skipToNormal);

    // Should skip to normal mode (PDO or PPS depending on menu)
    TEST_ASSERT_TRUE(harness.getState().currentState == State::NORMAL_PPS ||
                     harness.getState().currentState == State::NORMAL_PDO);
}

/**
 * Test voltage adjustment in PPS mode
 */
void test_voltage_adjustment_in_pps() {
    TestHarness harness;
    harness.setupNormalPPSState();

    TEST_ASSERT_EQUAL(State::NORMAL_PPS, harness.getState().currentState);

    // User rotates encoder to adjust voltage
    int initialVoltage = harness.getState().targetVoltage;

    Action adjustUp = Action::encoderRotated(1);
    harness.dispatch(adjustUp);

    // Voltage should have changed
    TEST_ASSERT_NOT_EQUAL(initialVoltage, harness.getState().targetVoltage);
    TEST_ASSERT_TRUE(harness.getDisplay().contains("mV")); // Shows target in mV
}

/**
 * Test output enable/disable with button press
 */
void test_output_toggle() {
    TestHarness harness;
    harness.setupNormalPPSState();

    TEST_ASSERT_FALSE(harness.getState().outputEnabled);

    // User presses output button to enable output
    Action enableOutput = Action::outputButtonPressed();
    harness.dispatch(enableOutput);

    TEST_ASSERT_TRUE(harness.getState().outputEnabled);
    // Should show animation when output enabled
    TEST_ASSERT_TRUE(harness.getDisplay().contains("[XBMP]"));

    // User presses output button again to disable output
    Action disableOutput = Action::outputButtonPressed();
    harness.dispatch(disableOutput);

    TEST_ASSERT_FALSE(harness.getState().outputEnabled);
}

/**
 * Test display mode switching: Normal → Energy → Chart → Normal (via encoder when in ADJUST_NONE)
 */
void test_mode_switching() {
    TestHarness harness;
    harness.setupNormalPPSState();

    // Enable output (sets supply_adjust_mode to ADJUST_NONE)
    Action enableOutput = Action::outputButtonPressed();
    harness.dispatch(enableOutput);

    // Send sensor update
    Action updateSensors = Action::sensorsRead(12000, 2000, 12000, 25);
    harness.dispatch(updateSensors);

    // Should be in normal mode with ADJUST_NONE
    TEST_ASSERT_EQUAL(OUTPUT_NORMAL, harness.getState().output_display_mode);
    TEST_ASSERT_EQUAL(ADJUST_NONE, harness.getState().supply_adjust_mode);
    TEST_ASSERT_TRUE(harness.getDisplay().contains("12.00"));
    TEST_ASSERT_TRUE(harness.getDisplay().contains("2.00"));

    harness.clearDisplay();

    // Rotate encoder to switch to energy mode (encoder switches display when ADJUST_NONE)
    Action rotateEncoder1 = Action::encoderRotated(1);
    harness.dispatch(rotateEncoder1);

    TEST_ASSERT_EQUAL(OUTPUT_ENERGY, harness.getState().output_display_mode);
    // Energy mode shows units with voltage/current
    TEST_ASSERT_TRUE(harness.getDisplay().contains("12.00V"));
    TEST_ASSERT_TRUE(harness.getDisplay().contains("2.00A"));
    TEST_ASSERT_TRUE(harness.getDisplay().contains("Wh"));
    TEST_ASSERT_TRUE(harness.getDisplay().contains("Ah"));

    harness.clearDisplay();

    // Rotate encoder again to switch to chart mode
    Action rotateEncoder2 = Action::encoderRotated(1);
    harness.dispatch(rotateEncoder2);

    TEST_ASSERT_EQUAL(OUTPUT_CHART, harness.getState().output_display_mode);

    harness.clearDisplay();

    // Rotate encoder again to switch back to normal
    Action rotateEncoder3 = Action::encoderRotated(1);
    harness.dispatch(rotateEncoder3);

    TEST_ASSERT_EQUAL(OUTPUT_NORMAL, harness.getState().output_display_mode);
}

/**
 * Test menu navigation with encoder
 */
void test_menu_navigation() {
    TestHarness harness;

    // Load menu items first
    MenuItem items[3];
    items[0].isPPS = false;
    items[0].voltage_mv = 5000;
    items[0].maxCurrent_ma = 3000;
    items[0].pdoIndex = 0;

    items[1].isPPS = false;
    items[1].voltage_mv = 9000;
    items[1].maxCurrent_ma = 3000;
    items[1].pdoIndex = 1;

    items[2].isPPS = true;
    items[2].voltage_mv = 3300;
    items[2].maxVoltage_mv = 21000;
    items[2].maxCurrent_ma = 5000;
    items[2].pdoIndex = 2;

    Action loadMenu = Action::menuItemsLoaded(items, 3, false);
    harness.dispatch(loadMenu);

    // Transition to OBTAIN
    Action bootTimeout = Action::stateTimeout(3000);
    harness.dispatch(bootTimeout);

    // Enter menu by rotating encoder (from OBTAIN state)
    Action enterMenu = Action::encoderRotated(1);
    harness.dispatch(enterMenu);

    TEST_ASSERT_EQUAL(State::MENU, harness.getState().currentState);
    TEST_ASSERT_EQUAL(0, harness.getState().menuPosition);

    // User rotates encoder to move down menu (delta -1 moves down)
    Action moveDown = Action::encoderRotated(-1);
    harness.dispatch(moveDown);

    TEST_ASSERT_EQUAL(1, harness.getState().menuPosition);

    // User rotates encoder to move down again
    Action moveDown2 = Action::encoderRotated(-1);
    harness.dispatch(moveDown2);

    TEST_ASSERT_EQUAL(2, harness.getState().menuPosition);

    // User long-presses encoder to select PPS item
    Action selectItem = Action::encoderButtonLongPressed();
    harness.dispatch(selectItem);

    TEST_ASSERT_EQUAL(State::NORMAL_PPS, harness.getState().currentState);
}

/**
 * Test CV/CC mode display
 */
void test_cv_cc_mode_display() {
    TestHarness harness;
    harness.setupNormalPPSState();

    // Initially in CV mode
    TEST_ASSERT_EQUAL(MODE_CV, harness.getState().supply_mode);
    TEST_ASSERT_TRUE(harness.getDisplay().contains("CV"));
}

/**
 * Test time display shows current session time
 *
 * This test verifies that when output is enabled for 2 seconds,
 * the energy display shows "00:02"
 */
void test_time_display_increments() {
    TestHarness harness;
    harness.setupNormalPPSState();

    // Enable output to start time tracking (sets supply_adjust_mode to ADJUST_NONE)
    harness.dispatch(Action::outputButtonPressed());
    TEST_ASSERT_TRUE(harness.getState().outputEnabled);
    TEST_ASSERT_EQUAL(ADJUST_NONE, harness.getState().supply_adjust_mode);

    // Rotate encoder to switch to energy display mode (encoder cycles display when ADJUST_NONE)
    harness.dispatch(Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_ENERGY, harness.getState().output_display_mode);

    // First sensor read starts the session timer at time=1000ms
    Action sensorRead1 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensorRead1.timestamp = 1000;
    harness.dispatch(sensorRead1);
    TEST_ASSERT_EQUAL(1000, harness.getState().currentSessionStartTime);

    // Second sensor read 2 seconds later (at time=3000ms)
    Action sensorRead2 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensorRead2.timestamp = 3000;
    harness.dispatch(sensorRead2);

    // The display should show "00:02" for 2 seconds of output time
    // NOTE: Currently this will FAIL because the renderer only shows historicalOutputTime,
    // which is 0 while output is still enabled. The renderer needs to calculate
    // current session duration from currentSessionStartTime.
    TEST_ASSERT_TRUE(harness.getDisplay().contains("00:02"));
}

// ===== Test Runner =====

void setUp(void) {}
void tearDown(void) {}

#ifdef UNIT_TEST
int main(int argc, char **argv) {
    UNITY_BEGIN();
#else
void setup() {
    delay(2000);
    UNITY_BEGIN();
#endif

    // Integration tests
    RUN_TEST(test_boot_sequence);
    RUN_TEST(test_voltage_adjustment_in_pps);
    RUN_TEST(test_output_toggle);
    RUN_TEST(test_mode_switching);
    RUN_TEST(test_menu_navigation);
    RUN_TEST(test_cv_cc_mode_display);
    RUN_TEST(test_time_display_increments);

#ifdef UNIT_TEST
    return UNITY_END();
}
#else
    UNITY_END();
}

void loop() {
    // Nothing to do here
}
#endif
