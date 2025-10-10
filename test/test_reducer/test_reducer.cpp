#include <unity.h>
#include <stdio.h>
#include "AppState.h"
#include "Action.h"
#include "StateReducer.h"

// Test helper to create a default state
static AppState createDefaultState() {
    AppState state;
    state.currentState = State::BOOT;
    state.targetVoltage = 5000;
    state.targetCurrent = 1000;
    state.outputEnabled = false;
    state.supply_mode = MODE_CV;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.output_display_mode = OUTPUT_NORMAL;
    state.version = 0;
    return state;
}

// ===== Version / Dirty Detection Tests =====

void test_reducer_increments_version_on_change() {
    AppState state = createDefaultState();
    Action action = Action::outputButtonPressed();

    AppState newState = reduce(state, action);

    TEST_ASSERT_EQUAL(1, newState.version);
    TEST_ASSERT_TRUE(newState.dirty(state));
}

void test_reducer_no_version_increment_when_no_change() {
    AppState state = createDefaultState();
    Action action = Action::noAction();

    AppState newState = reduce(state, action);

    TEST_ASSERT_EQUAL(0, newState.version);
    TEST_ASSERT_FALSE(newState.dirty(state));
}

// ===== Output Button Tests =====

void test_output_button_toggles_output() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;  // Must be in NORMAL state
    state.outputEnabled = false;

    AppState newState = reduce(state, Action::outputButtonPressed());

    TEST_ASSERT_TRUE(newState.outputEnabled);
    TEST_ASSERT_TRUE(newState.dirty(state));
}

void test_output_button_toggles_back() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;  // Must be in NORMAL state
    state.outputEnabled = true;

    AppState newState = reduce(state, Action::outputButtonPressed());

    TEST_ASSERT_FALSE(newState.outputEnabled);
}

// ===== Encoder Tests =====

void test_encoder_rotated_adjusts_voltage() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.targetVoltage = 5000;
    state.voltageIncrementIndex = 2; // 1000mV increment

    AppState newState = reduce(state, Action::encoderRotated(1));

    TEST_ASSERT_EQUAL(6000, newState.targetVoltage);
}

void test_encoder_rotated_adjusts_current() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = CURRENT_ADJUST;
    state.targetCurrent = 1000;
    state.currentIncrementIndex = 2; // 1000mA increment

    AppState newState = reduce(state, Action::encoderRotated(1));

    TEST_ASSERT_EQUAL(2000, newState.targetCurrent);
}

void test_encoder_disabled_in_energy_mode() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.output_display_mode = OUTPUT_ENERGY;
    state.targetVoltage = 5000;

    AppState newState = reduce(state, Action::encoderRotated(1));

    TEST_ASSERT_EQUAL(5000, newState.targetVoltage); // No change
    TEST_ASSERT_FALSE(newState.dirty(state));
}

// ===== Menu Navigation Tests =====

void test_encoder_navigates_menu() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 5;
    state.menuPosition = 2;

    AppState newState = reduce(state, Action::encoderRotated(1)); // delta=1

    TEST_ASSERT_EQUAL(1, newState.menuPosition); // 2 - 1 = 1
}

void test_menu_wraps_around_at_end() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 5;
    state.menuPosition = 4;

    AppState newState = reduce(state, Action::encoderRotated(-1)); // delta=-1 -> position+1

    TEST_ASSERT_EQUAL(0, newState.menuPosition); // Wrapped to 0
}

void test_menu_wraps_around_at_beginning() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 5;
    state.menuPosition = 0;

    AppState newState = reduce(state, Action::encoderRotated(1)); // delta=1 -> position-1

    TEST_ASSERT_EQUAL(4, newState.menuPosition); // Wrapped to 4
}

// ===== State Transition Tests =====

void test_boot_timeout_transitions_to_obtain() {
    AppState state = createDefaultState();
    state.currentState = State::BOOT;
    state.startTime = 1000;

    AppState newState = reduce(state, Action::stateTimeout(500));

    TEST_ASSERT_EQUAL(State::OBTAIN, newState.currentState);
}

void test_encoder_rotation_in_obtain_goes_to_menu() {
    AppState state = createDefaultState();
    state.currentState = State::OBTAIN;

    AppState newState = reduce(state, Action::encoderRotated(1));

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
}

void test_button_press_in_obtain_skips_to_normal() {
    AppState state = createDefaultState();
    state.currentState = State::OBTAIN;
    state.numMenuItems = 2;
    state.menuPosition = 0;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;
    state.menuItems[1].isPPS = false;
    state.menuItems[1].isHelp = false;

    AppState newState = reduce(state, Action::outputButtonPressed());

    TEST_ASSERT_EQUAL(State::NORMAL_PPS, newState.currentState);
}

// ===== Increment Index Tests =====

void test_encoder_button_cycles_voltage_increment() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.voltageIncrementIndex = 0;

    AppState newState = reduce(state, Action::encoderButtonPressed());

    TEST_ASSERT_EQUAL(1, newState.voltageIncrementIndex);
}

void test_increment_index_wraps_around() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.voltageIncrementIndex = 2;

    AppState newState = reduce(state, Action::encoderButtonPressed());

    TEST_ASSERT_EQUAL(0, newState.voltageIncrementIndex); // Wrapped
}

// ===== SelectVI Button Tests =====

void test_selectvi_toggles_adjust_mode() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = VOLTAGE_ADJUST;

    AppState newState = reduce(state, Action::selectVIButtonPressed());

    TEST_ASSERT_EQUAL(CURRENT_ADJUST, newState.supply_adjust_mode);
}

void test_selectvi_long_press_goes_to_menu() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;

    AppState newState = reduce(state, Action::selectVIButtonLongPressed());

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
}

// ===== Display Mode Tests =====

// ===== Timer Tests =====

void test_33ms_timer_increments_animation_counter() {
    AppState state = createDefaultState();
    state.counter_gif = 0;

    AppState newState = reduce(state, Action::timer33msElapsed());

    TEST_ASSERT_EQUAL(1, newState.counter_gif);
}

void test_animation_counter_wraps_at_28() {
    AppState state = createDefaultState();
    state.counter_gif = 27;

    AppState newState = reduce(state, Action::timer33msElapsed());

    TEST_ASSERT_EQUAL(0, newState.counter_gif);
}

void test_500ms_timer_toggles_cursor_blink() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;  // Cursor blink only works in NORMAL_PPS/QC
    state.supply_adjust_mode = VOLTAGE_ADJUST;  // Cursor only shows when actively adjusting
    state.cursorBlink = false;

    AppState newState = reduce(state, Action::timer500msElapsed());

    TEST_ASSERT_TRUE(newState.cursorBlink);
}

// ===== Energy Accumulation Tests =====

void test_energy_starts_session_when_output_enabled() {
    AppState state = createDefaultState();
    state.outputEnabled = true;
    state.currentSessionStartTime = 0;
    state.lastEnergyUpdate = 0;

    Action action = Action::sensorsRead(5000, 1000, 5000, 25);
    action.timestamp = 1000;  // Set explicit timestamp for testing

    AppState newState = reduce(state, action);

    TEST_ASSERT_EQUAL(1000, newState.currentSessionStartTime);
    TEST_ASSERT_EQUAL(1000, newState.lastEnergyUpdate);
}

void test_energy_accumulates_when_output_enabled() {
    AppState state = createDefaultState();
    state.outputEnabled = true;
    state.currentSessionStartTime = 1000;
    state.lastEnergyUpdate = 1000;
    state.accumulatedWh = 0.0;
    state.accumulatedAh = 0.0;

    // Simulate 500ms passing (must be < 1000ms per reducer logic)
    Action action = Action::sensorsRead(5000.0f, 1000.0f, 5000.0f, 25);
    action.timestamp = 1500;

    AppState newState = reduce(state, action);

    // 5V * 1A * (500ms / 3600000ms/h) = 0.000694 Wh
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000694, newState.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000139, newState.accumulatedAh);
}

void test_energy_accumulates_over_multiple_samples() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = false;
    state.currentSessionStartTime = 0;
    state.lastEnergyUpdate = 0;
    state.accumulatedWh = 0.0;
    state.accumulatedAh = 0.0;
    state.historicalOutputTime = 0;

    // Enable output at t=1000ms
    Action enableOutput = Action::outputButtonPressed();
    enableOutput.timestamp = 1000;
    state = reduce(state, enableOutput);
    TEST_ASSERT_TRUE(state.outputEnabled);

    // First sensor read at t=1000ms (starts session)
    Action sensor1 = Action::sensorsRead(12000, 2000, 12000, 25); // 12V, 2A
    sensor1.timestamp = 1000;
    state = reduce(state, sensor1);
    TEST_ASSERT_EQUAL(1000, state.currentSessionStartTime);
    TEST_ASSERT_EQUAL(1000, state.lastEnergyUpdate);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.0, state.accumulatedWh); // No accumulation on first read

    // Second sensor read at t=1100ms (100ms delta)
    Action sensor2 = Action::sensorsRead(12000, 2000, 12000, 25);
    sensor2.timestamp = 1100;
    state = reduce(state, sensor2);
    // 12V * 2A * (100ms / 3600000ms/h) = 24W * 0.0000278h = 0.000667 Wh
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000667, state.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000056, state.accumulatedAh); // 2A * 0.0000278h

    // Third sensor read at t=1200ms (another 100ms)
    Action sensor3 = Action::sensorsRead(12000, 2000, 12000, 25);
    sensor3.timestamp = 1200;
    state = reduce(state, sensor3);
    // Total: 2 * 0.000667 = 0.001334 Wh
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.001333, state.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000111, state.accumulatedAh);

    // Fourth sensor read at t=1300ms (another 100ms)
    Action sensor4 = Action::sensorsRead(12000, 2000, 12000, 25);
    sensor4.timestamp = 1300;
    state = reduce(state, sensor4);
    // Total: 3 * 0.000667 = 0.002 Wh
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.002, state.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000167, state.accumulatedAh);

    // Disable output at t=1400ms
    Action disableOutput = Action::outputButtonPressed();
    disableOutput.timestamp = 1400;
    state = reduce(state, disableOutput);
    TEST_ASSERT_FALSE(state.outputEnabled);

    // Fifth sensor read at t=1500ms (output disabled, should save session time)
    Action sensor5 = Action::sensorsRead(12000, 2000, 12000, 25);
    sensor5.timestamp = 1500;
    state = reduce(state, sensor5);

    // Energy should not have accumulated further
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.002, state.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000167, state.accumulatedAh);

    // Session time should be saved to history: (1400 - 1000) / 1000 = 0.4 seconds
    // Note: Session end happens on NEXT sensor read after output disabled
    TEST_ASSERT_EQUAL(0, state.historicalOutputTime); // Not updated yet
    TEST_ASSERT_EQUAL(0, state.currentSessionStartTime); // Session ended

    // Re-enable output at t=2000ms
    Action enableOutput2 = Action::outputButtonPressed();
    enableOutput2.timestamp = 2000;
    state = reduce(state, enableOutput2);
    TEST_ASSERT_TRUE(state.outputEnabled);

    // Sixth sensor read at t=2000ms (starts new session)
    Action sensor6 = Action::sensorsRead(12000, 2000, 12000, 25);
    sensor6.timestamp = 2000;
    state = reduce(state, sensor6);
    TEST_ASSERT_EQUAL(2000, state.currentSessionStartTime);

    // Seventh sensor read at t=2100ms (100ms delta in new session)
    Action sensor7 = Action::sensorsRead(12000, 2000, 12000, 25);
    sensor7.timestamp = 2100;
    state = reduce(state, sensor7);
    // Energy continues to accumulate from previous total
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.002667, state.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.000222, state.accumulatedAh);
}

void test_energy_accumulation_with_varying_voltage() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = false;
    state.currentSessionStartTime = 0;
    state.lastEnergyUpdate = 0;
    state.accumulatedWh = 0.0;
    state.accumulatedAh = 0.0;
    state.historicalOutputTime = 0;

    unsigned long timestamp = 0;
    int voltage_mv = 5000; // Start at 5V
    int current_ma = 1000; // Constant 1A
    double expectedWh = 0.0;
    double expectedAh = 0.0;

    // Enable output at t=0
    Action enableOutput = Action::outputButtonPressed();
    enableOutput.timestamp = timestamp;
    state = reduce(state, enableOutput);
    TEST_ASSERT_TRUE(state.outputEnabled);

    // First sensor read at t=0 (starts session, no accumulation)
    Action sensorStart = Action::sensorsRead(voltage_mv, current_ma, voltage_mv, 25);
    sensorStart.timestamp = timestamp;
    state = reduce(state, sensorStart);
    TEST_ASSERT_EQUAL(0, state.currentSessionStartTime);
    TEST_ASSERT_EQUAL(0, state.lastEnergyUpdate);

    // 10 ticks with output ON (voltage increases by 100mV each tick)
    for (int i = 0; i < 10; i++) {
        timestamp += 100; // 100ms intervals
        voltage_mv += 100; // Increase voltage by 100mV (5.1V, 5.2V, ..., 6.0V)

        Action sensor = Action::sensorsRead(voltage_mv, current_ma, voltage_mv, 25);
        sensor.timestamp = timestamp;

        double prevWh = state.accumulatedWh;
        state = reduce(state, sensor);
        double newWh = state.accumulatedWh;

        // Track what actually accumulated
        if (newWh > prevWh) {
            double voltage = voltage_mv / 1000.0;
            double current = current_ma / 1000.0;
            double power_w = voltage * current;
            double deltaHours = 100.0 / 3600000.0;

            expectedWh += power_w * deltaHours;
            expectedAh += current * deltaHours;
        }
    }

    // After 10 ticks: voltage = 6000mV, time = 1000ms
    TEST_ASSERT_EQUAL(6000, state.vbus_voltage_mv);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, expectedWh, state.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, expectedAh, state.accumulatedAh);

    // Store accumulated values before turning off
    double whAtTurnOff = state.accumulatedWh;
    double ahAtTurnOff = state.accumulatedAh;

    // Disable output at t=1000ms
    Action disableOutput = Action::outputButtonPressed();
    disableOutput.timestamp = timestamp;
    state = reduce(state, disableOutput);
    TEST_ASSERT_FALSE(state.outputEnabled);

    // 20 ticks with output OFF (voltage continues to increase but no accumulation)
    for (int i = 0; i < 20; i++) {
        timestamp += 100;
        voltage_mv += 100;

        Action sensor = Action::sensorsRead(voltage_mv, current_ma, voltage_mv, 25);
        sensor.timestamp = timestamp;
        state = reduce(state, sensor);

        // Energy should NOT accumulate while output is off
        TEST_ASSERT_FLOAT_WITHIN(0.0001, whAtTurnOff, state.accumulatedWh);
        TEST_ASSERT_FLOAT_WITHIN(0.0001, ahAtTurnOff, state.accumulatedAh);
    }

    // After 20 more ticks: voltage = 8000mV, time = 3000ms
    // Session should have been saved on first sensor read after disable
    TEST_ASSERT_EQUAL(8000, state.vbus_voltage_mv);
    TEST_ASSERT_EQUAL(0, state.currentSessionStartTime); // Session ended
    TEST_ASSERT_EQUAL(1, state.historicalOutputTime); // (1000 - 0) / 1000 = 1 second

    // Re-enable output at t=3000ms
    Action enableOutput2 = Action::outputButtonPressed();
    enableOutput2.timestamp = timestamp;
    state = reduce(state, enableOutput2);
    TEST_ASSERT_TRUE(state.outputEnabled);

    // First sensor read of new session at t=3000ms (starts session, no accumulation)
    Action sensorRestart = Action::sensorsRead(voltage_mv, current_ma, voltage_mv, 25);
    sensorRestart.timestamp = timestamp;
    state = reduce(state, sensorRestart);
    TEST_ASSERT_EQUAL(3000, state.currentSessionStartTime);

    // 10 more ticks with output ON
    for (int i = 0; i < 10; i++) {
        timestamp += 100;
        voltage_mv += 100; // 8.1V, 8.2V, ..., 9.0V

        Action sensor = Action::sensorsRead(voltage_mv, current_ma, voltage_mv, 25);
        sensor.timestamp = timestamp;

        double prevWh = state.accumulatedWh;
        state = reduce(state, sensor);
        double newWh = state.accumulatedWh;

        // Track what actually accumulated
        if (newWh > prevWh) {
            double voltage = voltage_mv / 1000.0;
            double current = current_ma / 1000.0;
            double power_w = voltage * current;
            double deltaHours = 100.0 / 3600000.0;

            expectedWh += power_w * deltaHours;
            expectedAh += current * deltaHours;
        }
    }

    // After final 10 ticks: voltage = 9000mV, time = 4000ms
    TEST_ASSERT_EQUAL(9000, state.vbus_voltage_mv);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, expectedWh, state.accumulatedWh);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, expectedAh, state.accumulatedAh);

    // Verify total time: 1 second from first session + still in second session
    TEST_ASSERT_EQUAL(1, state.historicalOutputTime);
    TEST_ASSERT_EQUAL(3000, state.currentSessionStartTime); // Second session start time

    // Disable output at t=4000ms to complete the second session
    Action disableOutput2 = Action::outputButtonPressed();
    disableOutput2.timestamp = timestamp;
    state = reduce(state, disableOutput2);
    TEST_ASSERT_FALSE(state.outputEnabled);

    // Sensor read to trigger session time save
    Action sensorFinal = Action::sensorsRead(voltage_mv, current_ma, voltage_mv, 25);
    sensorFinal.timestamp = timestamp + 100;
    state = reduce(state, sensorFinal);

    // Now historicalOutputTime should include both sessions: (1000-0)/1000 + (4000-3000)/1000 = 2 seconds
    TEST_ASSERT_EQUAL(2, state.historicalOutputTime);
    TEST_ASSERT_EQUAL(0, state.currentSessionStartTime); // Session ended
}

void test_output_time_tracking() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = false;
    state.currentSessionStartTime = 0;
    state.historicalOutputTime = 0;

    // Enable output at t=1000ms
    Action enableOutput = Action::outputButtonPressed();
    enableOutput.timestamp = 1000;
    state = reduce(state, enableOutput);
    TEST_ASSERT_TRUE(state.outputEnabled);

    // First sensor read at t=1000ms starts session
    Action sensor1 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensor1.timestamp = 1000;
    state = reduce(state, sensor1);
    TEST_ASSERT_EQUAL(1000, state.currentSessionStartTime);
    TEST_ASSERT_EQUAL(0, state.historicalOutputTime); // No history yet

    // Second sensor read at t=2000ms (1 second into session)
    Action sensor2 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensor2.timestamp = 2000;
    state = reduce(state, sensor2);
    TEST_ASSERT_EQUAL(1000, state.currentSessionStartTime); // Still in session
    TEST_ASSERT_EQUAL(0, state.historicalOutputTime); // No history yet

    // Third sensor read at t=3500ms (2.5 seconds into session)
    Action sensor3 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensor3.timestamp = 3500;
    state = reduce(state, sensor3);
    TEST_ASSERT_EQUAL(1000, state.currentSessionStartTime); // Still in session
    TEST_ASSERT_EQUAL(0, state.historicalOutputTime); // No history yet

    // Disable output at t=4000ms (total session time: 3000ms = 3 seconds)
    Action disableOutput = Action::outputButtonPressed();
    disableOutput.timestamp = 4000;
    state = reduce(state, disableOutput);
    TEST_ASSERT_FALSE(state.outputEnabled);
    TEST_ASSERT_EQUAL(1000, state.currentSessionStartTime); // Not yet cleared

    // Sensor read after disable triggers session time save
    Action sensor4 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensor4.timestamp = 4100;
    state = reduce(state, sensor4);
    TEST_ASSERT_EQUAL(0, state.currentSessionStartTime); // Session cleared
    TEST_ASSERT_EQUAL(3, state.historicalOutputTime); // (4000 - 1000) / 1000 = 3 seconds

    // Enable output again at t=10000ms
    Action enableOutput2 = Action::outputButtonPressed();
    enableOutput2.timestamp = 10000;
    state = reduce(state, enableOutput2);
    TEST_ASSERT_TRUE(state.outputEnabled);

    // Start second session
    Action sensor5 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensor5.timestamp = 10000;
    state = reduce(state, sensor5);
    TEST_ASSERT_EQUAL(10000, state.currentSessionStartTime);
    TEST_ASSERT_EQUAL(3, state.historicalOutputTime); // Unchanged

    // Disable after 5 seconds
    Action disableOutput2 = Action::outputButtonPressed();
    disableOutput2.timestamp = 15000;
    state = reduce(state, disableOutput2);

    // Trigger save
    Action sensor6 = Action::sensorsRead(5000, 1000, 5000, 25);
    sensor6.timestamp = 15100;
    state = reduce(state, sensor6);
    TEST_ASSERT_EQUAL(0, state.currentSessionStartTime);
    TEST_ASSERT_EQUAL(8, state.historicalOutputTime); // 3 + (15000 - 10000) / 1000 = 8 seconds
}

// ===== CV/CC Mode Detection Tests =====

void test_cv_mode_when_voltage_not_limited() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = true;
    state.targetVoltage = 5000;
    state.targetCurrent = 3000;
    state.vbus_voltage_mv = 5000;
    state.ina_current_ma = 1000; // Current well below target

    AppState newState = reduce(state, Action::sensorsRead(5000, 1000, 5000, 25));

    TEST_ASSERT_EQUAL(MODE_CV, newState.supply_mode);
}

void test_cc_mode_when_current_limited() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = true;
    state.targetVoltage = 12000;
    state.targetCurrent = 3000;
    state.vbus_voltage_mv = 11000; // Voltage below target
    state.ina_current_ma = 2950;   // Current near target

    AppState newState = reduce(state, Action::sensorsRead(11000, 2950, 11000, 25));

    TEST_ASSERT_EQUAL(MODE_CC, newState.supply_mode);
}

// ===== Three-State Adjust Mode Tests =====

void test_selectvi_cycles_through_three_adjust_modes() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = ADJUST_NONE;

    // First press: ADJUST_NONE -> VOLTAGE_ADJUST
    AppState state1 = reduce(state, Action::selectVIButtonPressed());
    TEST_ASSERT_EQUAL(VOLTAGE_ADJUST, state1.supply_adjust_mode);

    // Second press: VOLTAGE_ADJUST -> CURRENT_ADJUST
    AppState state2 = reduce(state1, Action::selectVIButtonPressed());
    TEST_ASSERT_EQUAL(CURRENT_ADJUST, state2.supply_adjust_mode);

    // Third press: CURRENT_ADJUST -> ADJUST_NONE
    AppState state3 = reduce(state2, Action::selectVIButtonPressed());
    TEST_ASSERT_EQUAL(ADJUST_NONE, state3.supply_adjust_mode);
}

void test_encoder_switches_display_mode_when_adjust_none() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = ADJUST_NONE;
    state.output_display_mode = OUTPUT_NORMAL;

    // Rotate encoder: should switch to energy mode
    AppState state1 = reduce(state, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_ENERGY, state1.output_display_mode);

    // Rotate again: should switch to chart mode
    AppState state2 = reduce(state1, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_CHART, state2.output_display_mode);

    // Rotate again: should switch back to normal
    AppState state3 = reduce(state2, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_NORMAL, state3.output_display_mode);
}

void test_encoder_cycles_modes_but_doesnt_adjust_in_energy_and_chart() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = ADJUST_NONE;
    state.output_display_mode = OUTPUT_ENERGY;
    state.targetVoltage = 5000;

    // Rotate encoder in energy mode: should cycle to CHART mode (not adjust voltage)
    AppState state1 = reduce(state, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_CHART, state1.output_display_mode);
    TEST_ASSERT_EQUAL(5000, state1.targetVoltage);  // Voltage unchanged

    // Rotate encoder in chart mode: should cycle to NORMAL mode (not adjust voltage)
    AppState state2 = reduce(state1, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_NORMAL, state2.output_display_mode);
    TEST_ASSERT_EQUAL(5000, state2.targetVoltage);  // Voltage unchanged

    // Now test that adjustment doesn't work in ENERGY mode
    state.supply_adjust_mode = VOLTAGE_ADJUST;  // Try to adjust voltage
    state.output_display_mode = OUTPUT_ENERGY;

    AppState state3 = reduce(state, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_ENERGY, state3.output_display_mode);
    TEST_ASSERT_EQUAL(5000, state3.targetVoltage);  // Voltage unchanged (no adjustment in ENERGY)

    // Test that adjustment doesn't work in CHART mode
    state.output_display_mode = OUTPUT_CHART;

    AppState state4 = reduce(state, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(OUTPUT_CHART, state4.output_display_mode);
    TEST_ASSERT_EQUAL(5000, state4.targetVoltage);  // Voltage unchanged (no adjustment in CHART)
}

void test_selectvi_disabled_in_energy_and_chart_modes() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = ADJUST_NONE;
    state.output_display_mode = OUTPUT_ENERGY;

    // Press SelectVI in energy mode: should do nothing
    AppState state1 = reduce(state, Action::selectVIButtonPressed());
    TEST_ASSERT_EQUAL(ADJUST_NONE, state1.supply_adjust_mode);
    TEST_ASSERT_EQUAL(OUTPUT_ENERGY, state1.output_display_mode);

    // Switch to chart mode
    state.output_display_mode = OUTPUT_CHART;

    // Press SelectVI in chart mode: should do nothing
    AppState state2 = reduce(state, Action::selectVIButtonPressed());
    TEST_ASSERT_EQUAL(ADJUST_NONE, state2.supply_adjust_mode);
    TEST_ASSERT_EQUAL(OUTPUT_CHART, state2.output_display_mode);
}

void test_encoder_adjusts_voltage_when_votlage_adjust() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.output_display_mode = OUTPUT_NORMAL;
    state.targetVoltage = 5000;
    state.voltageIncrementIndex = 0; // 20mV increment

    // Set up PPS menu item with wide limits so we don't hit bounds
    state.numMenuItems = 1;
    state.menuPosition = 0;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 3300;
    state.menuItems[0].maxVoltage_mv = 21000;
    state.menuItems[0].maxCurrent_ma = 5000;

    // Rotate encoder: should adjust voltage, not display mode
    AppState newState = reduce(state, Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(5020, newState.targetVoltage);
    TEST_ASSERT_EQUAL(OUTPUT_NORMAL, newState.output_display_mode); // Unchanged
}

void test_output_button_does_nothing_in_menu() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.outputEnabled = false;

    AppState newState = reduce(state, Action::outputButtonPressed());

    // Output should not toggle in menu state
    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
    TEST_ASSERT_FALSE(newState.outputEnabled);
}

void test_output_enable_resets_to_adjust_none() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = false;
    state.supply_adjust_mode = VOLTAGE_ADJUST; // Currently adjusting voltage

    AppState newState = reduce(state, Action::outputButtonPressed());

    TEST_ASSERT_TRUE(newState.outputEnabled);
    TEST_ASSERT_EQUAL(ADJUST_NONE, newState.supply_adjust_mode); // Reset to none
}

void test_voltage_clamped_to_pps_limits() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.numMenuItems = 1;
    state.menuPosition = 0;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 3300;      // Min 3.3V
    state.menuItems[0].maxVoltage_mv = 21000;  // Max 21V
    state.targetVoltage = 20000;
    state.voltageIncrementIndex = 2; // 1000mV increment

    // Try to go above max
    AppState state1 = reduce(state, Action::encoderRotated(5)); // +5000mV
    TEST_ASSERT_EQUAL(21000, state1.targetVoltage); // Clamped to max

    // Try to go below min
    state.targetVoltage = 4000;
    AppState state2 = reduce(state, Action::encoderRotated(-5)); // -5000mV
    TEST_ASSERT_EQUAL(3300, state2.targetVoltage); // Clamped to min
}

void test_current_clamped_to_pps_limits() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = CURRENT_ADJUST;
    state.numMenuItems = 1;
    state.menuPosition = 0;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].maxCurrent_ma = 5000; // Max 5A
    state.targetCurrent = 4500;
    state.currentIncrementIndex = 2; // 1000mA increment

    // Try to go above max
    AppState state1 = reduce(state, Action::encoderRotated(2)); // +2000mA
    TEST_ASSERT_EQUAL(5000, state1.targetCurrent); // Clamped to max

    // Try to go below min (1A)
    state.targetCurrent = 1500;
    AppState state2 = reduce(state, Action::encoderRotated(-2)); // -2000mA
    TEST_ASSERT_EQUAL(1000, state2.targetCurrent); // Clamped to 1A min
}

// ===== Menu Selection Tests =====

void test_menu_select_pps_transitions_to_normal_pps() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 2;
    state.menuPosition = 0;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;

    AppState newState = reduce(state, Action::encoderButtonLongPressed());

    TEST_ASSERT_EQUAL(State::NORMAL_PPS, newState.currentState);
}

void test_menu_select_pps_sets_voltage_and_current() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.targetVoltage = 5000;  // Within valid range - should be preserved
    state.targetCurrent = 1000;  // Within valid range - should be preserved

    // Set up menu with PPS: 3.3V-21V @ 5A
    state.numMenuItems = 1;
    state.menuPosition = 0;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 3300;      // Min voltage
    state.menuItems[0].maxVoltage_mv = 21000;  // Max voltage
    state.menuItems[0].maxCurrent_ma = 5000;

    AppState newState = reduce(state, Action::encoderButtonPressed());

    TEST_ASSERT_EQUAL(State::NORMAL_PPS, newState.currentState);
    TEST_ASSERT_EQUAL(5000, newState.targetVoltage);   // Should preserve existing voltage (within range)
    TEST_ASSERT_EQUAL(1000, newState.targetCurrent);   // Should preserve existing current (within range)
}

void test_menu_select_pdo_transitions_to_normal_pdo() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 2;
    state.menuPosition = 1;
    state.menuItems[1].isPPS = false;
    state.menuItems[1].isHelp = false;

    AppState newState = reduce(state, Action::encoderButtonLongPressed());

    TEST_ASSERT_EQUAL(State::NORMAL_PDO, newState.currentState);
}

void test_menu_select_pdo_sets_voltage_and_current() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.targetVoltage = 21000;  // Start with different values
    state.targetCurrent = 5000;

    // Set up menu with 5V @ 3A PDO
    state.numMenuItems = 1;
    state.menuPosition = 0;
    state.menuItems[0].isPPS = false;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 5000;
    state.menuItems[0].maxCurrent_ma = 3000;

    AppState newState = reduce(state, Action::encoderButtonPressed());

    TEST_ASSERT_EQUAL(State::NORMAL_PDO, newState.currentState);
    TEST_ASSERT_EQUAL(5000, newState.targetVoltage);   // Should be set to PDO voltage
    TEST_ASSERT_EQUAL(3000, newState.targetCurrent);   // Should be set to PDO current
}

void test_entering_menu_turns_off_output() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = true;

    AppState newState = reduce(state, Action::selectVIButtonLongPressed());

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
    TEST_ASSERT_FALSE(newState.outputEnabled);  // Output should be turned off
}

void test_entering_menu_resets_energy_tracking() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.outputEnabled = true;
    state.accumulatedWh = 10.5;
    state.accumulatedAh = 2.3;
    state.historicalOutputTime = 3600;  // 1 hour
    state.currentSessionStartTime = 1000;

    AppState newState = reduce(state, Action::selectVIButtonLongPressed());

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
    TEST_ASSERT_EQUAL(0.0, newState.accumulatedWh);
    TEST_ASSERT_EQUAL(0.0, newState.accumulatedAh);
    TEST_ASSERT_EQUAL(0, newState.historicalOutputTime);
    TEST_ASSERT_EQUAL(0, newState.currentSessionStartTime);
}

void test_entering_menu_resets_display_mode() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.output_display_mode = OUTPUT_ENERGY;

    AppState newState = reduce(state, Action::selectVIButtonLongPressed());

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
    TEST_ASSERT_EQUAL(OUTPUT_NORMAL, newState.output_display_mode);
}

void test_entering_menu_resets_adjust_mode() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.supply_adjust_mode = VOLTAGE_ADJUST;

    AppState newState = reduce(state, Action::selectVIButtonLongPressed());

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
    TEST_ASSERT_EQUAL(ADJUST_NONE, newState.supply_adjust_mode);
}

void test_entering_menu_resets_increment_indices() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.voltageIncrementIndex = 1;
    state.currentIncrementIndex = 1;

    AppState newState = reduce(state, Action::selectVIButtonLongPressed());

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
    TEST_ASSERT_EQUAL(2, newState.voltageIncrementIndex);  // Reset to default (1000mV)
    TEST_ASSERT_EQUAL(2, newState.currentIncrementIndex);  // Reset to default (1000mA)
}

void test_entering_menu_clears_sensor_readings() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.vbus_voltage_mv = 12000;  // Old sensor reading
    state.ina_current_ma = 2500;

    AppState newState = reduce(state, Action::selectVIButtonLongPressed());

    TEST_ASSERT_EQUAL(State::MENU, newState.currentState);
    TEST_ASSERT_EQUAL(0, newState.vbus_voltage_mv);  // Cleared
    TEST_ASSERT_EQUAL(0, newState.ina_current_ma);   // Cleared
}

// ===== PDO Mode Tests =====

void test_encoder_rotation_disabled_in_pdo_mode() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PDO;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.targetVoltage = 5000;
    state.output_display_mode = OUTPUT_NORMAL;

    // Try to rotate encoder when in voltage adjust mode
    AppState newState = reduce(state, Action::encoderRotated(1));

    // Should not change voltage in PDO mode
    TEST_ASSERT_EQUAL(5000, newState.targetVoltage);
}

void test_encoder_switches_display_in_pdo_mode_when_adjust_none() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PDO;
    state.supply_adjust_mode = ADJUST_NONE;
    state.output_display_mode = OUTPUT_NORMAL;

    // Rotate encoder when in ADJUST_NONE mode
    AppState newState = reduce(state, Action::encoderRotated(1));

    // Should switch display mode in PDO mode when ADJUST_NONE
    TEST_ASSERT_EQUAL(OUTPUT_ENERGY, newState.output_display_mode);
}

void test_encoder_button_disabled_in_pdo_mode() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PDO;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.voltageIncrementIndex = 2;

    // Try to press encoder button
    AppState newState = reduce(state, Action::encoderButtonPressed());

    // Should not change increment index in PDO mode
    TEST_ASSERT_EQUAL(2, newState.voltageIncrementIndex);
}

void test_selectvi_button_disabled_in_pdo_mode() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PDO;
    state.supply_adjust_mode = ADJUST_NONE;

    // Try to press SelectVI button
    AppState newState = reduce(state, Action::selectVIButtonPressed());

    // Should not change adjust mode in PDO mode
    TEST_ASSERT_EQUAL(ADJUST_NONE, newState.supply_adjust_mode);
}

// ===== Test Runner =====

void setUp(void) {}
void tearDown(void) {}

#ifdef UNIT_TEST
int main(int argc, char **argv) {
    UNITY_BEGIN();
#else
void setup() {
    delay(2000); // Wait for serial monitor
    UNITY_BEGIN();
#endif

    // Version tests
    RUN_TEST(test_reducer_increments_version_on_change);
    RUN_TEST(test_reducer_no_version_increment_when_no_change);

    // Output button tests
    RUN_TEST(test_output_button_toggles_output);
    RUN_TEST(test_output_button_toggles_back);

    // Encoder tests
    RUN_TEST(test_encoder_rotated_adjusts_voltage);
    RUN_TEST(test_encoder_rotated_adjusts_current);
    RUN_TEST(test_encoder_disabled_in_energy_mode);

    // Menu navigation tests
    RUN_TEST(test_encoder_navigates_menu);
    RUN_TEST(test_menu_wraps_around_at_end);
    RUN_TEST(test_menu_wraps_around_at_beginning);

    // State transition tests
    RUN_TEST(test_boot_timeout_transitions_to_obtain);
    RUN_TEST(test_encoder_rotation_in_obtain_goes_to_menu);
    RUN_TEST(test_button_press_in_obtain_skips_to_normal);

    // Increment index tests
    RUN_TEST(test_encoder_button_cycles_voltage_increment);
    RUN_TEST(test_increment_index_wraps_around);

    // SelectVI button tests
    RUN_TEST(test_selectvi_toggles_adjust_mode);
    RUN_TEST(test_selectvi_long_press_goes_to_menu);

    // Display mode tests

    // Timer tests
    RUN_TEST(test_33ms_timer_increments_animation_counter);
    RUN_TEST(test_animation_counter_wraps_at_28);
    RUN_TEST(test_500ms_timer_toggles_cursor_blink);

    // Energy accumulation tests
    RUN_TEST(test_energy_starts_session_when_output_enabled);
    RUN_TEST(test_energy_accumulates_when_output_enabled);
    RUN_TEST(test_energy_accumulates_over_multiple_samples);
    RUN_TEST(test_energy_accumulation_with_varying_voltage);
    RUN_TEST(test_output_time_tracking);

    // CV/CC mode detection tests
    RUN_TEST(test_cv_mode_when_voltage_not_limited);
    RUN_TEST(test_cc_mode_when_current_limited);

    // Three-state adjust mode tests
    RUN_TEST(test_selectvi_cycles_through_three_adjust_modes);
    RUN_TEST(test_encoder_switches_display_mode_when_adjust_none);
    RUN_TEST(test_encoder_cycles_modes_but_doesnt_adjust_in_energy_and_chart);
    RUN_TEST(test_selectvi_disabled_in_energy_and_chart_modes);
    RUN_TEST(test_encoder_adjusts_voltage_when_votlage_adjust);
    RUN_TEST(test_output_button_does_nothing_in_menu);
    RUN_TEST(test_output_enable_resets_to_adjust_none);
    RUN_TEST(test_voltage_clamped_to_pps_limits);
    RUN_TEST(test_current_clamped_to_pps_limits);

    // Menu selection tests
    RUN_TEST(test_menu_select_pps_transitions_to_normal_pps);
    RUN_TEST(test_menu_select_pps_sets_voltage_and_current);
    RUN_TEST(test_menu_select_pdo_transitions_to_normal_pdo);
    RUN_TEST(test_menu_select_pdo_sets_voltage_and_current);
    RUN_TEST(test_entering_menu_turns_off_output);
    RUN_TEST(test_entering_menu_resets_energy_tracking);
    RUN_TEST(test_entering_menu_resets_display_mode);
    RUN_TEST(test_entering_menu_resets_adjust_mode);
    RUN_TEST(test_entering_menu_resets_increment_indices);
    RUN_TEST(test_entering_menu_clears_sensor_readings);

    // PDO mode tests
    RUN_TEST(test_encoder_rotation_disabled_in_pdo_mode);
    RUN_TEST(test_encoder_switches_display_in_pdo_mode_when_adjust_none);
    RUN_TEST(test_encoder_button_disabled_in_pdo_mode);
    RUN_TEST(test_selectvi_button_disabled_in_pdo_mode);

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
