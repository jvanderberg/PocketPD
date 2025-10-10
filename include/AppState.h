#ifndef APPSTATE_H
#define APPSTATE_H

#ifdef UNIT_TEST
#include "../test/Arduino_mock.h"
#else
#include <Arduino.h>
#endif

enum class State
{
    BOOT,
    OBTAIN,
    CAPDISPLAY,
    NORMAL_PPS,
    NORMAL_PDO,
    NORMAL_QC,
    MENU,
    HELP
};

enum Supply_Mode
{
    MODE_CV,
    MODE_CC
};

enum Supply_Adjust_Mode
{
    ADJUST_NONE,        // Not adjusting - encoder changes display mode
    VOTLAGE_ADJUST,     // Adjusting voltage
    CURRENT_ADJUST      // Adjusting current
};

enum Output_Display_Mode
{
    OUTPUT_NORMAL,
    OUTPUT_ENERGY,
    OUTPUT_CHART
};

/**
 * @brief Menu item representation
 */
struct MenuItem {
    bool isPPS;                   // true = PPS, false = PDO
    bool isHelp;                  // true = Help menu item
    int voltage_mv;               // For PDO: fixed voltage; for PPS: min voltage
    int maxVoltage_mv;            // For PPS: max voltage (unused for PDO)
    int maxCurrent_ma;            // Maximum current
    uint8_t pdoIndex;             // Index in AP33772's PDO array
};

/**
 * @brief Consolidated application state
 *
 * All mutable state lives here. This struct should be treated as immutable -
 * never modify fields directly. Instead, use the reducer pattern to create
 * new state from old state + actions.
 *
 * Memory layout: ~120 bytes total
 */
struct AppState {
    // ===== Version/Change Tracking =====
    uint32_t version = 0;             // Incremented on every state change
    // ===== Power Supply State =====
    int targetVoltage = 5000;         // Unit: mV (default 5V)
    int targetCurrent = 1000;         // Unit: mA (default 1A)
    int voltageIncrementIndex = 2;    // Index into voltageIncrement array (0=20mV, 1=100mV, 2=1000mV)
    int currentIncrementIndex = 2;    // Index into currentIncrement array (0=50mA, 1=100mA, 2=1000mA)

    // ===== Current State Machine State =====
    State currentState;               // Current FSM state (BOOT, OBTAIN, NORMAL_PPS, etc.)
    bool bootInitialized = false;
    bool obtainInitialized = false;
    bool displayCapInitialized = false;
    bool normalPPSInitialized = false;
    bool normalPDOInitialized = false;
    bool normalQCInitialized = false;

    // ===== Mode Flags =====
    Supply_Mode supply_mode;          // CV or CC mode
    Supply_Adjust_Mode supply_adjust_mode; // Voltage or Current adjustment
    Output_Display_Mode output_display_mode; // Normal or Energy display
    bool outputEnabled = false;       // Desired output state (true = on, false = off)

    // ===== Sensor Readings (updated each cycle) =====
    float ina_current_ma = 0.0f;      // Current reading from INA226 (mA)
    float vbus_voltage_mv = 0.0f;     // Bus voltage reading from INA226 (mV)
    float usbpd_voltage_mv = 0.0f;    // Voltage reading from USB-PD chip (mV)
    int temp_C = 0;                   // Temperature (°C)

    // ===== Encoder State =====
    int encoder_position = 0;
    int encoder_newPos = 0;

    // ===== Help State =====
    int helpScrollIndex = 0;          // Current scroll position in help text

    // ===== Timing State =====
    unsigned long startTime = 0;      // State transition timestamp

    // ===== Energy Tracking =====
    double accumulatedWh = 0.0;                // Accumulated watt-hours
    double accumulatedAh = 0.0;                // Accumulated amp-hours
    unsigned long lastEnergyUpdate = 0;        // Last time energy was calculated
    unsigned long energyStartTime = 0;         // Time when device was powered on
    unsigned long historicalOutputTime = 0;    // Total seconds output has been enabled (across sessions)
    unsigned long currentSessionStartTime = 0; // millis() when current output session started
    unsigned long totalOutputTimeSeconds = 0;  // Total time for display (historical + current session)

    // ===== Chart Data (circular buffer) =====
    static constexpr int CHART_SAMPLES = 128;  // Number of samples to store
    float chartVoltage[CHART_SAMPLES] = {0};   // Voltage samples (mV)
    float chartCurrent[CHART_SAMPLES] = {0};   // Current samples (mA)
    int chartWriteIndex = 0;                   // Next position to write
    int chartSampleCount = 0;                  // Total samples written (capped at CHART_SAMPLES)
    unsigned long lastChartSample = 0;         // Last time a chart sample was taken (millis)

    // ===== UI State =====
    int counter_gif = 0;              // Animation frame counter (0-27)
    bool cursorBlink = false;         // Cursor blink state (toggles every 500ms)
    bool buttonPressed = false;       // Generic button press flag

    // ===== Menu State =====
    MenuItem menuItems[8];            // Max 7 PDOs + QC3.0
    int menuPosition = 0;             // Current menu selection index
    int numMenuItems = 0;             // Total number of menu items available
    bool qc3Available = false;        // QC3.0 availability flag

    // ===== Helper Methods =====

    /**
     * @brief Check if this state is different from another state
     * @param other The state to compare against
     * @return true if states differ (version changed)
     */
    bool dirty(const AppState& other) const {
        return version != other.version;
    }
};

#endif // APPSTATE_H
