#include <Arduino.h>
#include "AppState.h"
#include "Action.h"
#include "StateReducer.h"
#include "SideEffects.h"
#include "RenderManager.h"
#include "Hardware.h"
#include <U8g2lib.h>

// Global state
AppState currentState;
AppState previousState;

// Render manager
RenderManager<U8G2> renderManager;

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
        Hardware& hw = Hardware::get();
        renderManager.render(currentState, hw.u8g2);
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

    // TODO: Implement QC3.0 detection (currently not implemented in original code either)
    // QC3.0 would be detected via D+/D- voltage levels on the USB lines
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

    // Load settings from EEPROM
    Settings loadedSettings;
    if (hw.eepromHandler.loadSettings(loadedSettings)) {
        currentState.targetVoltage = loadedSettings.targetVoltage;
        currentState.targetCurrent = loadedSettings.targetCurrent;
        currentState.menuPosition = loadedSettings.menuPosition;
        Serial.printf("Settings loaded from EEPROM: V=%dmV, I=%dmA, Menu=%d\n",
                      loadedSettings.targetVoltage, loadedSettings.targetCurrent, loadedSettings.menuPosition);
    } else {
        // Use defaults already set in AppState
        Serial.println("Using default settings");
    }

    // Initial render
    renderManager.render(currentState, hw.u8g2);
}

void loop() {
    Hardware& hw = Hardware::get();
    static unsigned long lastSensorRead = 0;
    static unsigned long lastTimerTick33ms = 0;
    static unsigned long lastTimerTick500ms = 0;
    static unsigned long bootTransitionTime = 0;
    static unsigned long obtainTransitionTime = 0;
    static unsigned long capdisplayTransitionTime = 0;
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

    // Boot sequence state transitions
    if (currentState.currentState == State::BOOT && bootTransitionTime == 0 && now - currentState.startTime >= 500) {
        bootTransitionTime = now;
        dispatch(Action::stateTimeout(now - currentState.startTime));
    }

    if (currentState.currentState == State::OBTAIN && obtainTransitionTime == 0 && now - currentState.startTime >= 1500) {
        obtainTransitionTime = now;
        dispatch(Action::stateTimeout(now - currentState.startTime));
    }

    if (currentState.currentState == State::CAPDISPLAY && capdisplayTransitionTime == 0 && now - currentState.startTime >= 3000) {
        capdisplayTransitionTime = now;
        dispatch(Action::stateTimeout(now - currentState.startTime));
    }

    // 33ms timer tick for animation
    if (now - lastTimerTick33ms >= 33) {
        lastTimerTick33ms = now;
        dispatch(Action::timer33msElapsed());
    }

    // 500ms timer tick for cursor blink
    if (now - lastTimerTick500ms >= 500) {
        lastTimerTick500ms = now;
        dispatch(Action::timer500msElapsed());
    }
}
