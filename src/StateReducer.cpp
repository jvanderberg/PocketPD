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
            if (state.output_display_mode == OUTPUT_ENERGY) {
                // Encoder button disabled in energy mode - no change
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

        case ActionType::SELECTVI_BUTTON_PRESSED: {
            if (state.output_display_mode == OUTPUT_ENERGY) {
                // SelectVI button disabled in energy mode - no change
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

        case ActionType::OUTPUT_BUTTON_PRESSED: {
            // Toggle output state
            next.outputEnabled = !state.outputEnabled;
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
            // In MENU state: select current menu item
            if (state.currentState == State::MENU) {
                // Transition logic would check menu.menuPosition here
                // For now, simplified:
                next.currentState = State::NORMAL_PPS;
                next.startTime = action.timestamp;
                next.normalPPSInitialized = false;
            }
            break;
        }

        case ActionType::SENSORS_READ: {
            // Update sensor readings in state
            next.ina_current_ma = action.payload.sensorData.current_ma;
            next.vbus_voltage_mv = action.payload.sensorData.voltage_mv;
            next.temp_C = action.payload.sensorData.temp_c;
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
                // Transition to initial mode (simplified - would check EEPROM)
                next.currentState = State::NORMAL_PPS;
                next.startTime = action.timestamp;
            }
            break;
        }

        case ActionType::TIMER_33MS_ELAPSED: {
            // Timer tick - increment animation counter
            next.counter_gif = (state.counter_gif + 1) % 28;
            break;
        }

        case ActionType::TIMER_500MS_ELAPSED: {
            // Timer toggle - no state change needed (flag used directly in render)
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
