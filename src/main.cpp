#include <Arduino.h>
#include "AppState.h"
#include "Action.h"
#include "StateReducer.h"
#include "SideEffects.h"
#include "ViewManager.h"
#include "Hardware.h"
#include "Logger.h"
#include <U8g2lib.h>

// Global state
AppState currentState;
AppState previousState;

// Render manager
ViewManager<U8G2> viewManager;
static bool renderRequested = false;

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

        // Request render on next 33ms tick to avoid blocking button polling
        renderRequested = true;
    }
}

// Helper to load menu items from hardware
void loadMenuItems() {
#ifdef TEST_MODE
    // Test mode: Create fake menu items for testing without USB-PD
    // Create 8 items total (7 PDOs + Help) to test menu scrolling
    MenuItem items[8] = {}; // Zero-initialize

    // PDO: 5V @ 3A
    items[0].isPPS = false;
    items[0].isHelp = false;
    items[0].voltage_mv = 5000;
    items[0].maxVoltage_mv = 0;
    items[0].maxCurrent_ma = 3000;
    items[0].pdoIndex = 0;

    // PDO: 9V @ 3A
    items[1].isPPS = false;
    items[1].isHelp = false;
    items[1].voltage_mv = 9000;
    items[1].maxVoltage_mv = 0;
    items[1].maxCurrent_ma = 3000;
    items[1].pdoIndex = 1;

    // PDO: 12V @ 3A
    items[2].isPPS = false;
    items[2].isHelp = false;
    items[2].voltage_mv = 12000;
    items[2].maxVoltage_mv = 0;
    items[2].maxCurrent_ma = 3000;
    items[2].pdoIndex = 2;

    // PDO: 15V @ 3A
    items[3].isPPS = false;
    items[3].isHelp = false;
    items[3].voltage_mv = 15000;
    items[3].maxVoltage_mv = 0;
    items[3].maxCurrent_ma = 3000;
    items[3].pdoIndex = 3;

    // PDO: 20V @ 3A
    items[4].isPPS = false;
    items[4].isHelp = false;
    items[4].voltage_mv = 20000;
    items[4].maxVoltage_mv = 0;
    items[4].maxCurrent_ma = 3000;
    items[4].pdoIndex = 4;

    // PPS: 3.3V-11V @ 5A
    items[5].isPPS = true;
    items[5].isHelp = false;
    items[5].voltage_mv = 3300;
    items[5].maxVoltage_mv = 11000;
    items[5].maxCurrent_ma = 5000;
    items[5].pdoIndex = 5;

    // PPS: 3.3V-21V @ 5A
    items[6].isPPS = true;
    items[6].isHelp = false;
    items[6].voltage_mv = 3300;
    items[6].maxVoltage_mv = 21000;
    items[6].maxCurrent_ma = 5000;
    items[6].pdoIndex = 6;

    // Help menu item (last)
    items[7].isPPS = false;
    items[7].isHelp = true;
    items[7].voltage_mv = 0;
    items[7].maxVoltage_mv = 0;
    items[7].maxCurrent_ma = 0;
    items[7].pdoIndex = 0;

    dispatch(Action::menuItemsLoaded(items, 8, false));
#else
    Hardware& hw = Hardware::get();

    MenuItem items[8] = {}; // Zero-initialize
    int itemCount = 0;

    for (byte i = 0; i < hw.usbpd.getNumPDO() && itemCount < 7; i++) {
        items[itemCount].pdoIndex = i;
        items[itemCount].isHelp = false;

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

    // Add Help menu item (last)
    items[itemCount].isPPS = false;
    items[itemCount].isHelp = true;
    items[itemCount].voltage_mv = 0;
    items[itemCount].maxVoltage_mv = 0;
    items[itemCount].maxCurrent_ma = 0;
    items[itemCount].pdoIndex = 0;
    itemCount++;

    // TODO: Implement QC3.0 detection (currently not implemented in original code either)
    // QC3.0 would be detected via D+/D- voltage levels on the USB lines
    bool qc3Available = false;

    dispatch(Action::menuItemsLoaded(items, itemCount, qc3Available));
#endif
}

void setup() {
    Serial.begin(115200);

    Hardware& hw = Hardware::get();
    hw.init();

#ifdef TEST_MODE
    // Show TEST MODE screen
    hw.u8g2.clearBuffer();
    hw.u8g2.setFont(u8g2_font_profont12_tr);
    hw.u8g2.drawStr(0, 20, "TEST MODE");
    hw.u8g2.drawStr(0, 35, "Connect serial");
    hw.u8g2.drawStr(0, 50, "Press any button");
    hw.u8g2.sendBuffer();

    // Wait for button press
    while (!hw.button_encoder.isButtonPressed() &&
           !hw.button_output.isButtonPressed() &&
           !hw.button_selectVI.isButtonPressed()) {
        delay(10);
    }

    Logger::println("\n\n=== PocketPD Starting (TEST MODE) ===");
#else
    Logger::println("\n\n=== PocketPD Starting ===");
#endif

    // Initialize state
    currentState.currentState = State::BOOT;
    currentState.startTime = millis();

    // Load settings from EEPROM
    Settings loadedSettings;
    if (hw.eepromHandler.loadSettings(loadedSettings)) {
        currentState.targetVoltage = loadedSettings.targetVoltage;
        currentState.targetCurrent = loadedSettings.targetCurrent;
        currentState.menuPosition = loadedSettings.menuPosition;
        Logger::printf("Settings loaded from EEPROM: V=%dmV, I=%dmA, Menu=%d\n",
                      loadedSettings.targetVoltage, loadedSettings.targetCurrent, loadedSettings.menuPosition);
        Logger::printf("After loading into currentState: V=%dmV, I=%dmA\n",
                      currentState.targetVoltage, currentState.targetCurrent);
    } else {
        // Use defaults already set in AppState
        Logger::println("Using default settings");
    }

    // Initial render
    viewManager.render(currentState, hw.u8g2);
}

void loop() {
    Hardware& hw = Hardware::get();
    static unsigned long lastSensorRead = 0;
    static unsigned long lastTimerTick33ms = 0;
    static unsigned long lastTimerTick500ms = 0;
    static unsigned long bootTransitionTime = 0;
    static unsigned long obtainTransitionTime = 0;
    static unsigned long capdisplayTransitionTime = 0;
    static unsigned long fpsCounter = 0;
    static unsigned long lastFpsReport = 0;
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
    // Must call isButtonPressed() first to update button state, then check long press
    int encoderPressed = hw.button_encoder.isButtonPressed();
    if (hw.button_encoder.longPressedFlag) {
        hw.button_encoder.clearLongPressedFlag();
        dispatch(Action::encoderButtonLongPressed());
    } else if (encoderPressed) {
        dispatch(Action::encoderButtonPressed());
    }

    int outputPressed = hw.button_output.isButtonPressed();
    if (hw.button_output.longPressedFlag) {
        hw.button_output.clearLongPressedFlag();
        dispatch(Action::outputButtonLongPressed());
    } else if (outputPressed) {
        dispatch(Action::outputButtonPressed());
    }

    int selectVIPressed = hw.button_selectVI.isButtonPressed();
    if (hw.button_selectVI.longPressedFlag) {
        hw.button_selectVI.clearLongPressedFlag();
        dispatch(Action::selectVIButtonLongPressed());
    } else if (selectVIPressed) {
        dispatch(Action::selectVIButtonPressed());
    }

    // Read sensors every 100ms
    if (now - lastSensorRead >= 100) {
        lastSensorRead = now;
#ifdef TEST_MODE
        // Test mode: Fake sensor readings that match target values
        float ina_voltage = currentState.targetVoltage;
        float ina_current = currentState.outputEnabled ? currentState.targetCurrent : 0;
        float usbpd_voltage = currentState.targetVoltage;
        int temp = 25;  // Room temperature
#else
        float ina_voltage = hw.ina226.getBusVoltage_mV();
        float ina_current = hw.ina226.getCurrent_mA();
        float usbpd_voltage = hw.usbpd.readVoltage();
        int temp = 0;  // TODO: INA226 doesn't have getTemperature, need to add if available
#endif
        dispatch(Action::sensorsRead(ina_voltage, ina_current, usbpd_voltage, temp));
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

    // 33ms timer tick for animation and rendering
    if (now - lastTimerTick33ms >= 33) {
        lastTimerTick33ms = now;
        dispatch(Action::timer33msElapsed());

        // Render display only if state changed (to avoid blocking button polling unnecessarily)
        if (renderRequested) {
            viewManager.render(currentState, hw.u8g2);
            renderRequested = false;
            fpsCounter++;
        }
    }

    // FPS reporting (every 5 seconds)
    if (now - lastFpsReport >= 5000) {
        float fps = fpsCounter / 5.0f;
        Logger::printf("Render FPS: %.1f (%.1f%% of target 30 FPS)\n", fps, (fps / 30.0f) * 100.0f);
        fpsCounter = 0;
        lastFpsReport = now;
    }

    // 500ms timer tick for cursor blink
    if (now - lastTimerTick500ms >= 500) {
        lastTimerTick500ms = now;
        dispatch(Action::timer500msElapsed());
    }
}
