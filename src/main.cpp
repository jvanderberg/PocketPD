#include <Arduino.h>
#include "AppState.h"
#include "Action.h"
#include "StateReducer.h"
#include "SideEffects.h"
#include "ViewManager.h"
#include "Hardware.h"
#include "Logger.h"
#include "MenuLoader.h"
#include <U8g2lib.h>

// Global state
AppState currentState;
AppState previousState;

// Render manager
ViewManager<U8G2> viewManager;
static bool renderRequested = false;

// Dispatch function
void dispatch(const Action& action) {
    previousState = currentState;
    currentState = reduce(currentState, action);

    // Apply side effects if state changed
    if (currentState.dirty(previousState)) {
        SideEffects::apply(previousState, currentState);

        // Request render on next 33ms tick to avoid blocking button polling
        renderRequested = true;
    }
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

#ifdef TEST_MODE
    // Populate chart with ~3/4 random data to test boundary conditions
    const int numSamples = (AppState::CHART_SAMPLES * 3) / 4;  // 81 samples for 108 capacity
    Logger::printf("TEST MODE: Populating chart with %d random samples\n", numSamples);

    for (int i = 0; i < numSamples; i++) {
        // Random voltage between 5V and 20V
        currentState.chartVoltage[i] = 5000.0f + (random(15000) / 1000.0f) * 1000.0f;
        // Random current between 0.5A and 4A
        currentState.chartCurrent[i] = 500.0f + (random(3500) / 1000.0f) * 1000.0f;
    }
    currentState.chartWriteIndex = numSamples % AppState::CHART_SAMPLES;
    currentState.chartSampleCount = numSamples;
#endif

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
        MenuLoadResult menuResult = loadMenuItems();
        dispatch(Action::menuItemsLoaded(menuResult.items, menuResult.itemCount, menuResult.qc3Available));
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
