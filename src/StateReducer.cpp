#include "StateReducer.h"
#include "Logger.h"

// Configuration constants (in Flash/ROM)
static constexpr int VOLTAGE_INCREMENTS[3] = {20, 100, 1000};  // mV
static constexpr int CURRENT_INCREMENTS[3] = {50, 100, 1000};  // mA

static constexpr long BOOT_TO_OBTAIN_TIMEOUT = 500;
static constexpr long OBTAIN_TO_CAPDISPLAY_TIMEOUT = 1500;
static constexpr long DISPLAYCAP_TO_NORMAL_TIMEOUT = 3000;

/**
 * @brief Helper function to select a menu item and transition to appropriate state
 *
 * Preserves existing voltage/current if they're valid for the selected PPS item.
 * For PDO items, always uses the fixed PDO values.
 */
static void selectMenuItem(AppState& next, const AppState& state, unsigned long timestamp) {
    if (state.menuPosition >= state.numMenuItems) {
        return;  // Invalid menu position
    }

    const MenuItem& selected = state.menuItems[state.menuPosition];

#ifndef UNIT_TEST
    Logger::print("selectMenuItem: current V=");
    Logger::print(state.targetVoltage);
    Logger::print("mV, I=");
    Logger::print(state.targetCurrent);
    Logger::println("mA");
#endif

    if (selected.isHelp) {
        // Help menu item selected - transition to HELP state
        next.currentState = State::HELP;
        next.startTime = timestamp;
        next.helpScrollIndex = 0;  // Reset scroll position
#ifndef UNIT_TEST
        Logger::println("  Selected Help");
#endif
    } else if (selected.isPPS) {
        next.currentState = State::NORMAL_PPS;
#ifndef UNIT_TEST
        Logger::print("  PPS range: ");
        Logger::print(selected.voltage_mv);
        Logger::print("-");
        Logger::print(selected.maxVoltage_mv);
        Logger::print("mV @ ");
        Logger::print(selected.maxCurrent_ma);
        Logger::println("mA");
#endif

        // Keep existing voltage/current if valid for this PPS item, otherwise use defaults
        if (state.targetVoltage < selected.voltage_mv || state.targetVoltage > selected.maxVoltage_mv) {
            next.targetVoltage = selected.voltage_mv;  // Use min voltage as default
#ifndef UNIT_TEST
            Logger::print("  Voltage out of range, using default: ");
            Logger::println(next.targetVoltage);
#endif
        } else {
#ifndef UNIT_TEST
            Logger::print("  Voltage in range, preserving: ");
            Logger::println(state.targetVoltage);
#endif
        }
        if (state.targetCurrent < 1000 || state.targetCurrent > selected.maxCurrent_ma) {
            next.targetCurrent = selected.maxCurrent_ma;  // Use max current as default
#ifndef UNIT_TEST
            Logger::print("  Current out of range, using default: ");
            Logger::println(next.targetCurrent);
#endif
        } else {
#ifndef UNIT_TEST
            Logger::print("  Current in range, preserving: ");
            Logger::println(state.targetCurrent);
#endif
        }
    } else {
        next.currentState = State::NORMAL_PDO;
        // For PDO, always use the fixed values
        next.targetVoltage = selected.voltage_mv;
        next.targetCurrent = selected.maxCurrent_ma;
#ifndef UNIT_TEST
        Logger::println("  PDO: using fixed values");
#endif
    }

#ifndef UNIT_TEST
    Logger::print("  Result: V=");
    Logger::print(next.targetVoltage);
    Logger::print("mV, I=");
    Logger::print(next.targetCurrent);
    Logger::println("mA");
#endif

    next.startTime = timestamp;
}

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

            // In HELP state: scroll help text
            if (state.currentState == State::HELP) {
                next.helpScrollIndex = state.helpScrollIndex - delta;  // Negative delta scrolls down
                // Bounds checking
                if (next.helpScrollIndex < 0) {
                    next.helpScrollIndex = 0;
                }
                // Max scroll is enforced in view based on content length
                break;
            }

            // In ADJUST_NONE mode: encoder switches display mode (works in all display modes)
            if (state.supply_adjust_mode == ADJUST_NONE) {
                // Cycle through display modes: NORMAL -> ENERGY -> CHART -> NORMAL
                if (state.output_display_mode == OUTPUT_NORMAL) {
                    if (delta > 0) {
                        next.output_display_mode = OUTPUT_ENERGY;
                    } else {
                        next.output_display_mode = OUTPUT_CHART;
                    }

                } else if (state.output_display_mode == OUTPUT_ENERGY) {
                    if (delta > 0) {
                        next.output_display_mode = OUTPUT_CHART;
                    } else {
                        next.output_display_mode = OUTPUT_NORMAL;
                    }
                } else {
                    if (delta > 0) {
                        next.output_display_mode = OUTPUT_NORMAL;
                    } else {
                        next.output_display_mode = OUTPUT_ENERGY;
                    }
                }
                break;
            }

            // In PDO, ENERGY or CHART mode: encoder is disabled for voltage/current adjustment
            if (state.output_display_mode == OUTPUT_ENERGY || state.output_display_mode == OUTPUT_CHART ||
                state.currentState == State::NORMAL_PDO ) {
                return state;
            }

            // Adjust voltage or current with bounds checking
            if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
                int increment = VOLTAGE_INCREMENTS[state.voltageIncrementIndex];
                next.targetVoltage = state.targetVoltage + (delta * increment);

                // Apply voltage limits based on current state
                if (state.currentState == State::NORMAL_PPS) {
                    // PPS mode: use PPS voltage limits
                    const MenuItem& current = state.menuItems[state.menuPosition];
                    if (current.isPPS) {
                        if (next.targetVoltage < current.voltage_mv) {
                            next.targetVoltage = current.voltage_mv;
                        } else if (next.targetVoltage > current.maxVoltage_mv) {
                            next.targetVoltage = current.maxVoltage_mv;
                        }
                    }
                } 
            } else if (state.supply_adjust_mode == CURRENT_ADJUST) {
                int increment = CURRENT_INCREMENTS[state.currentIncrementIndex];
                next.targetCurrent = state.targetCurrent + (delta * increment);

                // Apply current limits
                if (state.currentState == State::NORMAL_PPS) {
                    // PPS mode: use PPS current limits
                    const MenuItem& current = state.menuItems[state.menuPosition];
                    if (current.isPPS) {
                        if (next.targetCurrent < 1000) {
                            next.targetCurrent = 1000;  // Minimum 1A
                        } else if (next.targetCurrent > current.maxCurrent_ma) {
                            next.targetCurrent = current.maxCurrent_ma;
                        }
                    }
                }
            }
            break;
        }

        case ActionType::ENCODER_BUTTON_PRESSED: {
            // In HELP state: return to MENU
            if (state.currentState == State::HELP) {
                next.currentState = State::MENU;
                next.startTime = action.timestamp;
                break;
            }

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

            // In MENU state: select current menu item and transition
            if (state.currentState == State::MENU && state.menuPosition < state.numMenuItems) {
                selectMenuItem(next, state, action.timestamp);
                break;
            }

            // In PDO mode: encoder button is always disabled (no voltage/current adjustment)
            if (state.currentState == State::NORMAL_PDO) {
                return state;
            }

            // In PPS/QC modes: encoder button is disabled in ENERGY/CHART modes or ADJUST_NONE
            if (state.currentState == State::NORMAL_PPS || state.currentState == State::NORMAL_QC) {
                if (state.output_display_mode == OUTPUT_ENERGY ||
                    state.output_display_mode == OUTPUT_CHART ||
                    state.supply_adjust_mode == ADJUST_NONE) {
                    return state;
                }
            }

            // Cycle increment index (only when actively adjusting voltage or current)
            if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
                next.voltageIncrementIndex = (state.voltageIncrementIndex + 1) % 3;
            } else if (state.supply_adjust_mode == CURRENT_ADJUST) {
                next.currentIncrementIndex = (state.currentIncrementIndex + 1) % 3;
            }
            break;
        }

        case ActionType::OUTPUT_BUTTON_PRESSED: {
            // In HELP state: return to MENU
            if (state.currentState == State::HELP) {
                next.currentState = State::MENU;
                next.startTime = action.timestamp;
                break;
            }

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

             // In MENU state: select current menu item and transition
            if (state.currentState == State::MENU && state.menuPosition < state.numMenuItems) {
                selectMenuItem(next, state, action.timestamp);
                break;
            }

            if (state.currentState == State::NORMAL_PPS ||
                state.currentState == State::NORMAL_PDO ||
                state.currentState == State::NORMAL_QC) {
                // Toggle output state (only in NORMAL states)
                next.outputEnabled = !state.outputEnabled;

                // When turning output on, reset to ADJUST_NONE mode
                if (next.outputEnabled) {
                    next.supply_adjust_mode = ADJUST_NONE;
                }
                break;
            }
            
        }

        case ActionType::SELECTVI_BUTTON_PRESSED: {
            // In HELP state: return to MENU
            if (state.currentState == State::HELP) {
                next.currentState = State::MENU;
                next.startTime = action.timestamp;
                break;
            }

            // In PDO mode: SelectVI button is disabled (no voltage/current adjustment)
            if (state.currentState == State::NORMAL_PDO) {
                return state;
            }

            // In ENERGY or CHART mode: SelectVI button is disabled
            if (state.output_display_mode == OUTPUT_ENERGY || state.output_display_mode == OUTPUT_CHART) {
                return state;
            }

            // During OBTAIN/CAPDISPLAY: skip to initial mode
            if (state.currentState == State::OBTAIN || state.currentState == State::CAPDISPLAY) {
                bool isPPS = state.numMenuItems > 0 &&
                             state.menuPosition < state.numMenuItems &&
                             state.menuItems[state.menuPosition].isPPS;

                next.currentState = isPPS ? State::NORMAL_PPS : State::NORMAL_PDO;
                next.startTime = action.timestamp;
                next.supply_adjust_mode = ADJUST_NONE;
                break;
            }

  
            // Cycle through: ADJUST_NONE -> VOTLAGE_ADJUST -> CURRENT_ADJUST -> ADJUST_NONE
            if (state.supply_adjust_mode == ADJUST_NONE) {
                next.supply_adjust_mode = VOTLAGE_ADJUST;
            } else if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
                next.supply_adjust_mode = CURRENT_ADJUST;
            } else {
                next.supply_adjust_mode = ADJUST_NONE;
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

                // Reset state when entering menu
                next.outputEnabled = false;
                next.output_display_mode = OUTPUT_NORMAL;
                next.supply_adjust_mode = ADJUST_NONE;
                next.voltageIncrementIndex = 2;  // Reset to default (1000mV)
                next.currentIncrementIndex = 2;  // Reset to default (1000mA)
                next.accumulatedWh = 0.0;
                next.accumulatedAh = 0.0;
                next.historicalOutputTime = 0;
                next.currentSessionStartTime = 0;
                next.totalOutputTimeSeconds = 0;
                next.vbus_voltage_mv = 0;  // Clear sensor readings
                next.ina_current_ma = 0;
                // Clear chart data
                next.chartWriteIndex = 0;
                next.chartSampleCount = 0;
                next.lastChartSample = 0;
                for (int i = 0; i < AppState::CHART_SAMPLES; i++) {
                    next.chartVoltage[i] = 0;
                    next.chartCurrent[i] = 0;
                }
            }
            break;
        }

        case ActionType::ENCODER_BUTTON_LONG_PRESSED: {
            // In MENU state: select current menu item and transition
            if (state.currentState == State::MENU && state.menuPosition < state.numMenuItems) {
                selectMenuItem(next, state, action.timestamp);
            }
            break;
        }

        case ActionType::SENSORS_READ: {
            // In MENU and CAPDISPLAY states, sensors aren't displayed - no need to update state
            if (state.currentState == State::MENU ||
                state.currentState == State::CAPDISPLAY) {
                return state;
            }

            // Update sensor readings in state (clamp current to non-negative)
            next.ina_current_ma = (action.payload.sensorData.ina_current_ma < 0) ? 0 : action.payload.sensorData.ina_current_ma;
            next.vbus_voltage_mv = action.payload.sensorData.ina_voltage_mv;
            next.usbpd_voltage_mv = action.payload.sensorData.usbpd_voltage_mv;
            next.temp_C = action.payload.sensorData.temp_c;

            // Check if sensor values actually changed
            bool sensorsChanged = (state.ina_current_ma != action.payload.sensorData.ina_current_ma ||
                                   state.vbus_voltage_mv != action.payload.sensorData.ina_voltage_mv ||
                                   state.usbpd_voltage_mv != action.payload.sensorData.usbpd_voltage_mv ||
                                   state.temp_C != action.payload.sensorData.temp_c);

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

                // Calculate total time for display: historical + current session
                unsigned long currentSessionSeconds = (currentTime - state.currentSessionStartTime) / 1000;
                next.totalOutputTimeSeconds = state.historicalOutputTime + currentSessionSeconds;

                // Chart sampling: take a sample every 5 seconds when output is enabled
                if (currentTime - state.lastChartSample >= 5000) {
                    next.chartVoltage[state.chartWriteIndex] = next.vbus_voltage_mv;
                    next.chartCurrent[state.chartWriteIndex] = next.ina_current_ma;
                    next.chartWriteIndex = (state.chartWriteIndex + 1) % AppState::CHART_SAMPLES;
                    next.chartSampleCount = (state.chartSampleCount < AppState::CHART_SAMPLES)
                                          ? state.chartSampleCount + 1
                                          : AppState::CHART_SAMPLES;
                    next.lastChartSample = currentTime;
                }
            } else {
                // Output disabled - save current session time to historical
                if (state.currentSessionStartTime > 0) {
                    unsigned long sessionDuration = (action.timestamp - state.currentSessionStartTime) / 1000;
                    next.historicalOutputTime += sessionDuration;
                    next.currentSessionStartTime = 0;
                }
                // Update display time to match historical (no current session)
                next.totalOutputTimeSeconds = next.historicalOutputTime;

                // Check if we need to update state
                // If sensors didn't change and session already ended, no state change needed
                if (!sensorsChanged && state.currentSessionStartTime == 0) {
                    return state;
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
                if (state.numMenuItems > 0 && state.menuPosition < state.numMenuItems) {
                    selectMenuItem(next, state, action.timestamp);
                    next.supply_adjust_mode = VOTLAGE_ADJUST;
                } else {
                    // No menu items - stay in current state
                    return state;
                }
            }
            break;
        }

        case ActionType::TIMER_33MS_ELAPSED: {
            // Timer tick - increment animation counter
            // Boot sequence: always animate
            if (state.currentState == State::BOOT ||
                state.currentState == State::OBTAIN ||
                state.currentState == State::CAPDISPLAY) {
                next.counter_gif = (state.counter_gif + 1) % 28;
            }
            // Normal modes: only animate chevron when output is enabled
            else if ((state.currentState == State::NORMAL_PPS ||
                      state.currentState == State::NORMAL_PDO ||
                      state.currentState == State::NORMAL_QC) && state.outputEnabled) {
                next.counter_gif = (state.counter_gif + 1) % 28;
            } else {
                // No animation needed
                return state;
            }
            break;
        }

        case ActionType::TIMER_500MS_ELAPSED: {
            // Toggle cursor blink state - only when actively adjusting voltage/current
            if ((state.currentState == State::NORMAL_PPS || state.currentState == State::NORMAL_QC) &&
                state.supply_adjust_mode != ADJUST_NONE) {
                next.cursorBlink = !state.cursorBlink;
            } else {
                // No cursor shown - no state change needed
                return state;
            }
            break;
        }

        case ActionType::MENU_ITEMS_LOADED: {
            // Populate menu items from hardware data
            for (int i = 0; i < action.payload.menuData.numItems && i < 8; i++) {
                next.menuItems[i].isPPS = action.payload.menuData.items[i].isPPS;
                next.menuItems[i].isHelp = action.payload.menuData.items[i].isHelp;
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
