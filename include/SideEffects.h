#ifndef SIDE_EFFECTS_H
#define SIDE_EFFECTS_H

#include "AppState.h"
#include <PocketPDPinOut.h>
#include <Arduino.h>

/**
 * @brief Side effects handler
 *
 * Compares old state vs new state and performs hardware actions
 * based on what changed.
 *
 * This is where state becomes reality:
 * - GPIO writes
 * - I2C commands to USB-PD controller
 * - OLED updates
 * - EEPROM writes
 * - etc.
 */
class SideEffects {
public:
    /**
     * @brief Apply side effects based on state changes
     *
     * Compares previous state to new state and performs necessary
     * hardware operations.
     *
     * @param prevState Previous state (before reducer)
     * @param newState New state (after reducer)
     */
    static void apply(const AppState& prevState, const AppState& newState);

private:
    /**
     * @brief Handle state transitions and initialization
     */
    static void handleStateTransition(const AppState& prevState, const AppState& newState);

    /**
     * @brief Handle output enable/disable
     */
    static void handleOutputChange(const AppState& prevState, const AppState& newState);

    /**
     * @brief Handle voltage/current changes
     */
    static void handlePowerSupplyChange(const AppState& prevState, const AppState& newState);

    /**
     * @brief Handle EEPROM saves
     */
    static void handleEEPROMSave(const AppState& prevState, const AppState& newState);
};

#endif // SIDE_EFFECTS_H
