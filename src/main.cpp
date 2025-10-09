#include <Arduino.h>
#include "AppState.h"
#include "Action.h"
#include "StateReducer.h"
#include "SideEffects.h"
#include "Renderer.h"
#include "Hardware.h"

// Global state
AppState currentState;
AppState previousState;

// Renderers
BootRenderer bootRenderer;
CapabilityRenderer capabilityRenderer;
NormalRenderer normalRenderer;
EnergyRenderer energyRenderer;
MenuRenderer menuRenderer;

// Forward declarations
void loadMenuItems();

// Dispatch function
void dispatch(const Action& action) {
    previousState = currentState;
    currentState = reduce(currentState, action);

    // Apply side effects if state changed
    if (currentState.dirty(previousState)) {
        SideEffects::apply(previousState, currentState);

        // Handle state-specific initialization after side effects
        if (previousState.currentState != currentState.currentState) {
            // State transition occurred
            if (currentState.currentState == State::OBTAIN && !currentState.obtainInitialized) {
                // Wait for OBTAIN to initialize, then load menu items
                // This will be called after usbpd.begin() completes
            } else if (currentState.currentState == State::CAPDISPLAY && !currentState.displayCapInitialized) {
                loadMenuItems();
            }
        }

        // Render based on current state
        switch (currentState.currentState) {
            case State::BOOT:
                bootRenderer.render(currentState);
                break;
            case State::OBTAIN:
                // No specific render during OBTAIN (or use a loading screen)
                break;
            case State::CAPDISPLAY:
                capabilityRenderer.render(currentState);
                break;
            case State::NORMAL_PPS:
            case State::NORMAL_PDO:
            case State::NORMAL_QC:
                if (currentState.output_display_mode == OUTPUT_ENERGY) {
                    energyRenderer.render(currentState);
                } else {
                    normalRenderer.render(currentState);
                }
                break;
            case State::MENU:
                menuRenderer.render(currentState);
                break;
            default:
                break;
        }
    }
}

// Helper to load menu items from hardware
void loadMenuItems() {
    Hardware& hw = Hardware::get();

    MenuItem items[8];
    int itemCount = 0;

    for (byte i = 0; i < hw.usbpd.getNumPDO() && itemCount < 8; i++) {
        items[itemCount].pdoIndex = i;

        if (i == hw.usbpd.getPPSIndex() && hw.usbpd.existPPS) {
            items[itemCount].isPPS = true;
            items[itemCount].voltage_mv = hw.usbpd.getPPSMinVoltage(i);
            items[itemCount].maxVoltage_mv = hw.usbpd.getPPSMaxVoltage(i);
            items[itemCount].maxCurrent_ma = hw.usbpd.getPPSMaxCurrent(i);
        } else {
            items[itemCount].isPPS = false;
            items[itemCount].voltage_mv = hw.usbpd.getPDOVoltage(i);
            items[itemCount].maxVoltage_mv = 0;
            items[itemCount].maxCurrent_ma = hw.usbpd.getPDOMaxcurrent(i);
        }
        itemCount++;
    }

    // TODO: Add QC3.0 item if available
    bool qc3Available = false;

    dispatch(Action::menuItemsLoaded(items, itemCount, qc3Available));
}

void setup() {
    Serial.begin(115200);

    Hardware& hw = Hardware::get();
    hw.init();

    // Initialize state
    currentState.currentState = State::BOOT;
    currentState.startTime = millis();

    // Initial render
    bootRenderer.render(currentState);
}

void loop() {
    Hardware& hw = Hardware::get();
    static unsigned long lastSensorRead = 0;
    static unsigned long lastTimerTick = 0;
    unsigned long now = millis();

    // During OBTAIN state, load menu items after a delay
    if (currentState.currentState == State::OBTAIN &&
        !currentState.obtainInitialized &&
        (now - currentState.startTime) >= 1000) {
        loadMenuItems();
    }

    // Poll encoder
    hw.encoder.tick();
    int encoderDelta = (int8_t)hw.encoder.getDirection();
    if (encoderDelta != 0) {
        dispatch(Action::encoderRotated(encoderDelta));
    }

    // Poll buttons
    if (hw.button_encoder.isButtonPressed()) {
        dispatch(Action::encoderButtonPressed());
    }
    if (hw.button_encoder.longPressedFlag) {
        hw.button_encoder.clearLongPressedFlag();
        dispatch(Action::encoderButtonLongPressed());
    }

    if (hw.button_output.isButtonPressed()) {
        dispatch(Action::outputButtonPressed());
    }
    if (hw.button_output.longPressedFlag) {
        hw.button_output.clearLongPressedFlag();
        dispatch(Action::outputButtonLongPressed());
    }

    if (hw.button_selectVI.isButtonPressed()) {
        dispatch(Action::selectVIButtonPressed());
    }
    if (hw.button_selectVI.longPressedFlag) {
        hw.button_selectVI.clearLongPressedFlag();
        dispatch(Action::selectVIButtonLongPressed());
    }

    // Read sensors every 100ms
    if (now - lastSensorRead >= 100) {
        lastSensorRead = now;
        float voltage = hw.ina226.getBusVoltage_mV();
        float current = hw.ina226.getCurrent_mA();
        int temp = 0;  // TODO: INA226 doesn't have getTemperature, need to add if available
        dispatch(Action::sensorsRead(voltage, current, temp));
    }

    // Check state timeouts
    unsigned long elapsed = now - currentState.startTime;
    dispatch(Action::stateTimeout(elapsed));

    // 33ms timer tick for animation
    if (now - lastTimerTick >= 33) {
        lastTimerTick = now;
        dispatch(Action::timer33msElapsed());
    }
}
