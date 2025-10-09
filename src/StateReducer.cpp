#include "StateReducer.h"

// Configuration constants (in Flash/ROM)
static constexpr int VOLTAGE_INCREMENTS[3] = {20, 100, 1000};  // mV
static constexpr int CURRENT_INCREMENTS[3] = {50, 100, 1000};  // mA

static constexpr long BOOT_TO_OBTAIN_TIMEOUT = 500;
static constexpr long OBTAIN_TO_CAPDISPLAY_TIMEOUT = 1500;
static constexpr long DISPLAYCAP_TO_NORMAL_TIMEOUT = 3000;

/**
 * @brief Main reducer function
 *
 * Convention: If no state change, return original state (keeps version same).
 *             If state changes, return next (with incremented version).
 */
AppState reduce(const AppState& state, const Action& action) {
    AppState next = state;  // Copy current state
    next.version++;         // Increment version (only returned if state changes)

    switch (action.type) {
        case ActionType::ENCODER_ROTATED: {
            int delta = action.payload.encoderDelta;

            // During OBTAIN/CAPDISPLAY: go to MENU
            if (state.currentState == State::OBTAIN || state.currentState == State::CAPDISPLAY) {
                next.currentState = State::MENU;
                next.startTime = action.timestamp;
                break;
            }

            // In MENU state: adjust menu position
            if (state.currentState == State::MENU) {
                next.menuPosition = state.menuPosition - delta;

                // Wrap around
                if (next.menuPosition < 0) {
                    next.menuPosition = state.numMenuItems - 1;
                } else if (next.menuPosition >= state.numMenuItems) {
                    next.menuPosition = 0;
                }
                break;
            }

            if (state.output_display_mode == OUTPUT_ENERGY) {
                // Encoder disabled in energy mode - no change
                return state;
            }

            // Adjust voltage or current (bounds will be applied in side effects)
            if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
                int increment = VOLTAGE_INCREMENTS[state.voltageIncrementIndex];
                next.targetVoltage = state.targetVoltage + (delta * increment);
            } else {
                int increment = CURRENT_INCREMENTS[state.currentIncrementIndex];
                next.targetCurrent = state.targetCurrent + (delta * increment);
            }
            break;
        }

        case ActionType::ENCODER_BUTTON_PRESSED: {
            // During OBTAIN/CAPDISPLAY: skip to initial mode
            if (state.currentState == State::OBTAIN || state.currentState == State::CAPDISPLAY) {
                bool isPPS = state.numMenuItems > 0 &&
                             state.menuPosition < state.numMenuItems &&
                             state.menuItems[state.menuPosition].isPPS;

                next.currentState = isPPS ? State::NORMAL_PPS : State::NORMAL_PDO;
                next.startTime = action.timestamp;
                next.supply_adjust_mode = VOTLAGE_ADJUST;
                break;
            }

            if (state.output_display_mode == OUTPUT_ENERGY) {
                return state;
            }

            // Cycle increment index
            if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
                next.voltageIncrementIndex = (state.voltageIncrementIndex + 1) % 3;
            } else {
                next.currentIncrementIndex = (state.currentIncrementIndex + 1) % 3;
            }
            break;
        }

        case ActionType::OUTPUT_BUTTON_PRESSED: {
            // During OBTAIN/CAPDISPLAY: skip to initial mode
            if (state.currentState == State::OBTAIN || state.currentState == State::CAPDISPLAY) {
                bool isPPS = state.numMenuItems > 0 &&
                             state.menuPosition < state.numMenuItems &&
                             state.menuItems[state.menuPosition].isPPS;

                next.currentState = isPPS ? State::NORMAL_PPS : State::NORMAL_PDO;
                next.startTime = action.timestamp;
                next.supply_adjust_mode = VOTLAGE_ADJUST;
                break;
            }

            // Toggle output state
            next.outputEnabled = !state.outputEnabled;
            break;
        }

        case ActionType::SELECTVI_BUTTON_PRESSED: {
            // During OBTAIN/CAPDISPLAY: skip to initial mode
            if (state.currentState == State::OBTAIN || state.currentState == State::CAPDISPLAY) {
                bool isPPS = state.numMenuItems > 0 &&
                             state.menuPosition < state.numMenuItems &&
                             state.menuItems[state.menuPosition].isPPS;

                next.currentState = isPPS ? State::NORMAL_PPS : State::NORMAL_PDO;
                next.startTime = action.timestamp;
                next.supply_adjust_mode = VOTLAGE_ADJUST;
                break;
            }

            if (state.output_display_mode == OUTPUT_ENERGY) {
                return state;
            }

            // Toggle between voltage and current adjustment
            if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
                next.supply_adjust_mode = CURRENT_ADJUST;
            } else {
                next.supply_adjust_mode = VOTLAGE_ADJUST;
            }
            break;
        }

        case ActionType::SELECTVI_BUTTON_LONG_PRESSED: {
            // Long press transitions to MENU (from NORMAL states)
            if (state.currentState == State::NORMAL_PPS ||
                state.currentState == State::NORMAL_PDO ||
                state.currentState == State::NORMAL_QC) {
                next.currentState = State::MENU;
                next.startTime = action.timestamp;
            }
            break;
        }

        case ActionType::OUTPUT_BUTTON_LONG_PRESSED: {
            // Toggle display mode
            if (state.output_display_mode == OUTPUT_NORMAL) {
                next.output_display_mode = OUTPUT_ENERGY;
            } else {
                next.output_display_mode = OUTPUT_NORMAL;
            }
            break;
        }

        case ActionType::ENCODER_BUTTON_LONG_PRESSED: {
            // In MENU state: select current menu item and transition
            if (state.currentState == State::MENU && state.menuPosition < state.numMenuItems) {
                const MenuItem& selected = state.menuItems[state.menuPosition];

                if (selected.isPPS) {
                    next.currentState = State::NORMAL_PPS;
                } else {
                    next.currentState = State::NORMAL_PDO;
                    next.forceSave = true;  // Force immediate EEPROM save for PDO selection
                }

                next.startTime = action.timestamp;
            }
            break;
        }

        case ActionType::SENSORS_READ: {
            // Update sensor readings in state
            next.ina_current_ma = action.payload.sensorData.current_ma;
            next.vbus_voltage_mv = action.payload.sensorData.voltage_mv;
            next.temp_C = action.payload.sensorData.temp_c;

            // Detect CV/CC mode
            if (state.currentState == State::NORMAL_PPS && state.outputEnabled &&
                (state.targetVoltage >= state.vbus_voltage_mv + 50 + state.ina_current_ma * (0.166f + 0.022f + 0.005f)) &&
                (state.ina_current_ma >= state.targetCurrent - 150 && state.ina_current_ma <= state.targetCurrent + 150)) {
                next.supply_mode = MODE_CC;
            } else {
                next.supply_mode = MODE_CV;
            }

            // Update energy accumulation if output is enabled
            if (state.outputEnabled) {
                unsigned long currentTime = action.timestamp;

                // Start new session if needed
                if (state.currentSessionStartTime == 0) {
                    next.currentSessionStartTime = currentTime;
                    next.lastEnergyUpdate = currentTime;
                    break;
                }

                // Calculate energy since last update
                unsigned long deltaMs = currentTime - state.lastEnergyUpdate;

                // Only accumulate if we have a reasonable delta (0-1000ms)
                if (deltaMs > 0 && deltaMs < 1000) {
                    float voltage = next.vbus_voltage_mv / 1000.0f;
                    float current = next.ina_current_ma / 1000.0f;

                    if (isfinite(voltage) && isfinite(current) && voltage >= 0.0f && current >= 0.0f) {
                        double power_w = static_cast<double>(voltage) * static_cast<double>(current);
                        double deltaHours = static_cast<double>(deltaMs) / 3600000.0;

                        next.accumulatedWh += power_w * deltaHours;
                        next.accumulatedAh += static_cast<double>(current) * deltaHours;
                    }
                }

                next.lastEnergyUpdate = currentTime;
            } else {
                // Output disabled - save current session time to historical
                if (state.currentSessionStartTime > 0) {
                    unsigned long sessionDuration = (action.timestamp - state.currentSessionStartTime) / 1000;
                    next.historicalOutputTime += sessionDuration;
                    next.currentSessionStartTime = 0;
                }
            }
            break;
        }

        case ActionType::STATE_TIMEOUT: {
            unsigned long elapsed = action.payload.elapsed_ms;

            // State transition timeouts
            if (state.currentState == State::BOOT && elapsed >= BOOT_TO_OBTAIN_TIMEOUT) {
                next.currentState = State::OBTAIN;
                next.startTime = action.timestamp;
            } else if (state.currentState == State::OBTAIN && state.obtainInitialized && elapsed >= OBTAIN_TO_CAPDISPLAY_TIMEOUT) {
                next.currentState = State::CAPDISPLAY;
                next.startTime = action.timestamp;
            } else if (state.currentState == State::CAPDISPLAY && state.displayCapInitialized && elapsed >= DISPLAYCAP_TO_NORMAL_TIMEOUT) {
                // Transition to initial mode based on saved menu position
                // Determine state from menu items that were loaded
                bool isPPS = state.numMenuItems > 0 &&
                             state.menuPosition < state.numMenuItems &&
                             state.menuItems[state.menuPosition].isPPS;

                if (isPPS) {
                    next.currentState = State::NORMAL_PPS;
                } else if (state.numMenuItems > 0) {
                    next.currentState = State::NORMAL_PDO;
                } else {
                    // No menu items - stay in current state
                    return state;
                }

                next.startTime = action.timestamp;
                next.supply_adjust_mode = VOTLAGE_ADJUST;
            }
            break;
        }

        case ActionType::TIMER_33MS_ELAPSED: {
            // Timer tick - increment animation counter
            next.counter_gif = (state.counter_gif + 1) % 28;
            break;
        }

        case ActionType::TIMER_500MS_ELAPSED: {
            // Toggle cursor blink state
            next.cursorBlink = !state.cursorBlink;
            break;
        }

        case ActionType::MENU_ITEMS_LOADED: {
            // Populate menu items from hardware data
            for (int i = 0; i < action.payload.menuData.numItems && i < 8; i++) {
                next.menuItems[i].isPPS = action.payload.menuData.items[i].isPPS;
                next.menuItems[i].voltage_mv = action.payload.menuData.items[i].voltage_mv;
                next.menuItems[i].maxVoltage_mv = action.payload.menuData.items[i].maxVoltage_mv;
                next.menuItems[i].maxCurrent_ma = action.payload.menuData.items[i].maxCurrent_ma;
                next.menuItems[i].pdoIndex = action.payload.menuData.items[i].pdoIndex;
            }
            next.numMenuItems = action.payload.menuData.numItems;
            next.qc3Available = action.payload.menuData.qc3Available;

            // Mark OBTAIN as initialized when menu items are loaded
            if (state.currentState == State::OBTAIN) {
                next.obtainInitialized = true;
            }
            // Mark CAPDISPLAY as initialized when in that state
            if (state.currentState == State::CAPDISPLAY) {
                next.displayCapInitialized = true;
            }
            break;
        }

        case ActionType::NO_ACTION:
        default:
            // No change - return original state
            return state;
    }

    return next;  // RVO - state changed, return with incremented version
}
