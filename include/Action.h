#ifndef ACTION_H
#define ACTION_H

#ifdef UNIT_TEST
#include "../test/Arduino_mock.h"
#else
#include <Arduino.h>
#endif

/**
 * @brief Action types - pure events that occurred
 *
 * Actions represent WHAT HAPPENED, not what to do.
 * The reducer decides how to update state based on (current state, action).
 */
enum class ActionType {
    // ===== Input Events =====
    ENCODER_ROTATED,              // Encoder was rotated (payload = delta: -1, 1, etc.)
    ENCODER_BUTTON_PRESSED,       // Encoder button short press
    ENCODER_BUTTON_LONG_PRESSED,  // Encoder button long press

    OUTPUT_BUTTON_PRESSED,        // Output button short press
    OUTPUT_BUTTON_LONG_PRESSED,   // Output button long press

    SELECTVI_BUTTON_PRESSED,      // Select V/I button short press
    SELECTVI_BUTTON_LONG_PRESSED, // Select V/I button long press

    // ===== Timer Events =====
    TIMER_33MS_ELAPSED,           // 33ms timer tick (OLED update interval)
    TIMER_500MS_ELAPSED,          // 500ms timer tick (cursor blink)

    // ===== Time-based Events =====
    STATE_TIMEOUT,                // State elapsed time exceeded threshold

    // ===== Sensor Events =====
    SENSORS_READ,                 // Sensor readings available (payload: voltage, current, temp)

    // ===== System Events =====
    MENU_ITEMS_LOADED,            // Menu items loaded from hardware (payload: menu data)
    NO_ACTION,                    // No-op
};

/**
 * @brief Action payload data
 *
 * Different action types use different payload fields.
 * Only access the field that corresponds to the ActionType.
 */
struct ActionPayload {
    // For ENCODER_ROTATED
    int encoderDelta;

    // For SENSORS_READ
    struct {
        float ina_voltage_mv;     // INA226 bus voltage
        float ina_current_ma;     // INA226 current
        float usbpd_voltage_mv;   // USB-PD chip voltage
        int temp_c;
    } sensorData;

    // For STATE_TIMEOUT
    unsigned long elapsed_ms;

    // For MENU_ITEMS_LOADED (forward declare MenuItem from AppState.h)
    struct {
        struct {
            bool isPPS;
            bool isHelp;
            int voltage_mv;
            int maxVoltage_mv;
            int maxCurrent_ma;
            uint8_t pdoIndex;
        } items[8];
        int numItems;
        bool qc3Available;
    } menuData;

    // Default constructor
    ActionPayload() : encoderDelta(0) {}
};

/**
 * @brief Action - immutable event
 *
 * Represents something that happened in the system.
 * Created once, never modified.
 */
struct Action {
    ActionType type;
    ActionPayload payload;
    uint32_t timestamp;  // When this action was created (millis())

    // Default constructor
    Action() : type(ActionType::NO_ACTION), payload(), timestamp(millis()) {}

    // Simple action (no payload)
    explicit Action(ActionType t) : type(t), payload(), timestamp(millis()) {}

    // Action with timestamp
    Action(ActionType t, uint32_t ts) : type(t), payload(), timestamp(ts) {}

    // ===== Factory Methods =====

    static Action encoderRotated(int delta) {
        Action a(ActionType::ENCODER_ROTATED);
        a.payload.encoderDelta = delta;
        return a;
    }

    static Action encoderButtonPressed() {
        return Action(ActionType::ENCODER_BUTTON_PRESSED);
    }

    static Action encoderButtonLongPressed() {
        return Action(ActionType::ENCODER_BUTTON_LONG_PRESSED);
    }

    static Action outputButtonPressed() {
        return Action(ActionType::OUTPUT_BUTTON_PRESSED);
    }

    static Action outputButtonLongPressed() {
        return Action(ActionType::OUTPUT_BUTTON_LONG_PRESSED);
    }

    static Action selectVIButtonPressed() {
        return Action(ActionType::SELECTVI_BUTTON_PRESSED);
    }

    static Action selectVIButtonLongPressed() {
        return Action(ActionType::SELECTVI_BUTTON_LONG_PRESSED);
    }

    static Action timer33msElapsed() {
        return Action(ActionType::TIMER_33MS_ELAPSED);
    }

    static Action timer500msElapsed() {
        return Action(ActionType::TIMER_500MS_ELAPSED);
    }

    static Action stateTimeout(unsigned long elapsed_ms) {
        Action a(ActionType::STATE_TIMEOUT);
        a.payload.elapsed_ms = elapsed_ms;
        return a;
    }

    static Action sensorsRead(float ina_voltage_mv, float ina_current_ma, float usbpd_voltage_mv, int temp_c) {
        Action a(ActionType::SENSORS_READ);
        a.payload.sensorData.ina_voltage_mv = ina_voltage_mv;
        a.payload.sensorData.ina_current_ma = ina_current_ma;
        a.payload.sensorData.usbpd_voltage_mv = usbpd_voltage_mv;
        a.payload.sensorData.temp_c = temp_c;
        return a;
    }

    static Action noAction() {
        return Action(ActionType::NO_ACTION);
    }

    template<typename T>
    static Action menuItemsLoaded(const T items[], int numItems, bool qc3Available) {
        Action a(ActionType::MENU_ITEMS_LOADED);
        for (int i = 0; i < numItems && i < 8; i++) {
            a.payload.menuData.items[i].isPPS = items[i].isPPS;
            a.payload.menuData.items[i].isHelp = items[i].isHelp;
            a.payload.menuData.items[i].voltage_mv = items[i].voltage_mv;
            a.payload.menuData.items[i].maxVoltage_mv = items[i].maxVoltage_mv;
            a.payload.menuData.items[i].maxCurrent_ma = items[i].maxCurrent_ma;
            a.payload.menuData.items[i].pdoIndex = items[i].pdoIndex;
        }
        a.payload.menuData.numItems = numItems;
        a.payload.menuData.qc3Available = qc3Available;
        return a;
    }
};

#endif // ACTION_H
