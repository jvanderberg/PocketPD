#include "AppState.h"
#include "SideEffects.h"
#include "Hardware.h"
#include "Logger.h"

/**
 * @brief Apply all side effects based on state changes
 *
 * Called AFTER reducer runs. Compares old vs new state and performs
 * hardware actions only when specific fields changed.
 *
 * Note: Caller should check newState.dirty(prevState) before calling.
 */
void SideEffects::apply(const AppState& prevState, const AppState& newState) {
    handleStateTransition(prevState, newState);
    handleOutputChange(prevState, newState);
    handlePowerSupplyChange(prevState, newState);
    handleEEPROMSave(prevState, newState);
}

/**
 * @brief Handle state transitions requiring initialization
 */
void SideEffects::handleStateTransition(const AppState& prevState, const AppState& newState) {
    if (prevState.currentState == newState.currentState) {
        return;  // No state transition
    }

    Hardware& hw = Hardware::get();

    // Handle entering OBTAIN state
    if (newState.currentState == State::OBTAIN && !newState.obtainInitialized) {
        hw.usbpd.begin();
        Logger::println("USB-PD negotiation started");
    }

    Logger::print("State transition: ");
    Logger::print(static_cast<int>(prevState.currentState));
    Logger::print(" -> ");
    Logger::println(static_cast<int>(newState.currentState));
}

/**
 * @brief Handle output enable/disable GPIO
 *
 * When state.outputEnabled changes, update the physical GPIO pin.
 */
void SideEffects::handleOutputChange(const AppState& prevState, const AppState& newState) {
    if (prevState.outputEnabled != newState.outputEnabled) {
#ifndef TEST_MODE
        digitalWrite(pin_output_Enable, newState.outputEnabled ? HIGH : LOW);
#endif
        Logger::print("Output ");
        Logger::println(newState.outputEnabled ? "ENABLED" : "DISABLED");
#ifdef TEST_MODE
        Logger::println("  (TEST MODE - GPIO not toggled)");
#endif
    }
}

/**
 * @brief Handle voltage/current changes (USB-PD I2C commands)
 */
void SideEffects::handlePowerSupplyChange(const AppState& prevState, const AppState& newState) {
    // Check if we need to send USB-PD commands
    bool voltageOrCurrentChanged = (prevState.targetVoltage != newState.targetVoltage ||
                                    prevState.targetCurrent != newState.targetCurrent);

    // Also send when transitioning into NORMAL states (to apply EEPROM loaded values)
    bool transitionedToNormal = (prevState.currentState != newState.currentState &&
                                 (newState.currentState == State::NORMAL_PPS ||
                                  newState.currentState == State::NORMAL_PDO ||
                                  newState.currentState == State::NORMAL_QC));

    if (!voltageOrCurrentChanged && !transitionedToNormal) {
        return;  // No change needed
    }

#ifndef TEST_MODE
    Hardware& hw = Hardware::get();

    // Apply bounds and send to hardware
    int voltage = newState.targetVoltage;
    int current = newState.targetCurrent;

    if (newState.currentState == State::NORMAL_PPS && hw.usbpd.existPPS) {
        // PPS mode: constrain to PPS limits
        int minV = hw.usbpd.getPPSMinVoltage(hw.usbpd.getPPSIndex());
        int maxV = hw.usbpd.getPPSMaxVoltage(hw.usbpd.getPPSIndex());
        int maxC = hw.usbpd.getPPSMaxCurrent(hw.usbpd.getPPSIndex());

        voltage = constrain(voltage, minV, maxV);
        current = constrain(current, 1000, maxC);

        hw.usbpd.setSupplyVoltageCurrent(voltage, current);
    } else if (newState.currentState == State::NORMAL_PDO) {
        // PDO mode: use fixed values from PDO
        voltage = constrain(voltage, 5000, 20000);
        hw.usbpd.setVoltage(voltage);
    } else if (newState.currentState == State::NORMAL_QC) {
        // QC mode: 5V to 20V range
        voltage = constrain(voltage, 5000, 20000);
        hw.usbpd.setVoltage(voltage);
    }
#else
    int voltage = newState.targetVoltage;
    int current = newState.targetCurrent;
#endif

    Logger::print("Power supply change: ");
    Logger::print(voltage);
    Logger::print("mV @ ");
    Logger::print(current);
    Logger::println("mA");
#ifdef TEST_MODE
    Logger::println("  (TEST MODE - USB-PD not commanded)");
#endif
}


/**
 * @brief Handle EEPROM saves with debouncing
 *
 * Call this as many times as you want. It will only actually save to EEPROM
 * after EEPROM_SAVE_INTERVAL has elapsed since the last call.
 *
 * This prevents wear on flash when user is rapidly changing settings.
 */
void SideEffects::handleEEPROMSave(const AppState& prevState, const AppState& newState) {
    static AppState pendingState;
    static uint32_t lastUpdateTime = 0;
    static bool hasPendingSave = false;
    static uint32_t lastSavedVersion = 0;  // Track which state version we last saved

    // Check if settings changed
    bool settingsChanged = (prevState.targetVoltage != newState.targetVoltage ||
                           prevState.targetCurrent != newState.targetCurrent ||
                           prevState.menuPosition != newState.menuPosition);

    if (settingsChanged) {
        // Update pending state and reset timer
        pendingState = newState;
        lastUpdateTime = millis();
        hasPendingSave = true;
    }

    // Check if enough time has elapsed to actually save
    if (hasPendingSave && (millis() - lastUpdateTime >= EEPROM_SAVE_INTERVAL)) {
        // Only save if we haven't already saved this exact state version
        if (pendingState.version != lastSavedVersion) {
            Hardware& hw = Hardware::get();

            Settings settings;
            settings.targetVoltage = pendingState.targetVoltage;
            settings.targetCurrent = pendingState.targetCurrent;
            settings.menuPosition = pendingState.menuPosition;

            if (hw.eepromHandler.saveSettings(settings)) {
                hasPendingSave = false;
                lastSavedVersion = pendingState.version;
                Logger::println("Settings saved to EEPROM");
            }
        } else {
            // Already saved this version, clear pending flag
            hasPendingSave = false;
        }
    }
}
