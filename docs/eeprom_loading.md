# EEPROM State Loading

## Current Implementation

### What Gets Saved
```cpp
struct Settings {
    uint32_t crc;              // CRC checksum
    int32_t targetVoltage;     // mV
    int32_t targetCurrent;     // mA
    int32_t menuPosition;      // Menu selection
};
```

### When It's Loaded
Currently loaded in **two places**:

#### 1. Initial Mode Selection (CAPDISPLAY → NORMAL)
```cpp
// In handleInitialMode()
if (loadSettingsFromEEPROM(false)) {  // Load menu position only
    if (menu.menuPosition == usbpd.getPPSIndex())
        transitionTo(State::NORMAL_PPS);
    else
        transitionTo(State::NORMAL_PDO);
}
```

#### 2. NORMAL_PPS State Entry
```cpp
// In handleNormalPPSState() initialization
if (loadSettingsFromEEPROM(true)) {  // Load voltage & current
    usbpd.checkVoltageCurrent(targetVoltage, targetCurrent);
} else {
    targetVoltage = 5000;  // Default 5V
    targetCurrent = 1000;  // Default 1A
}
```

### When It's Saved
Saved in **NORMAL states** every loop iteration (debounced):

```cpp
// In update() for NORMAL_PPS, NORMAL_PDO, NORMAL_QC
saveSettingsToEEPROM();  // Called every loop, internally debounced
```

Internal debouncing:
```cpp
// Only saves if:
// 1. 2000ms elapsed since last change (EEPROM_SAVE_INTERVAL)
// 2. OR forceSave flag is set
```

## Reducer Pattern Approach

### Loading on Boot

**Option 1: Load in Initial State**
```cpp
// main.cpp or initialization
void setup() {
    // Hardware init...

    // Create initial state
    static AppState state;

    // Load EEPROM settings
    Settings settings;
    if (eepromHandler.loadSettings(settings)) {
        // Populate initial state from EEPROM
        state.targetVoltage = settings.targetVoltage;
        state.targetCurrent = settings.targetCurrent;
        // menuPosition would go into Menu class
    } else {
        // Use defaults (already set in AppState)
        state.targetVoltage = 5000;
        state.targetCurrent = 1000;
    }
}
```

**Option 2: EEPROM_LOADED Action**
```cpp
// During boot, once EEPROM is read:
if (eepromHandler.loadSettings(settings)) {
    Action action;
    action.type = ActionType::EEPROM_LOADED;
    action.payload.eepromData.voltage = settings.targetVoltage;
    action.payload.eepromData.current = settings.targetCurrent;

    state = reduce(state, action);
}
```

### Saving (Side Effect)

```cpp
void SideEffects::handleEEPROMSave(const AppState& prev, const AppState& next) {
    // Check if settings changed
    if (prev.targetVoltage != next.targetVoltage ||
        prev.targetCurrent != next.targetCurrent) {

        // Update debounce timestamp
        saveStamp = millis();
    }

    // Check debounce interval
    if (millis() - saveStamp >= EEPROM_SAVE_INTERVAL || next.forceSave) {
        Settings settings;
        settings.targetVoltage = next.targetVoltage;
        settings.targetCurrent = next.targetCurrent;
        settings.menuPosition = /* from Menu */;

        eepromHandler.saveSettings(settings);
        saveStamp = millis();
    }
}
```

## Recommended Approach

**Load once on boot** (Option 1) - simplest:
1. Initialize hardware
2. Load EEPROM → populate AppState
3. Enter main loop with loaded state

**Why not an action?**
- EEPROM is loaded exactly once at startup
- Not a recurring event
- Simpler to just initialize state directly

**Saving stays as side effect:**
- Happens reactively when state changes
- Debounced automatically
- No special action needed

## Example Boot Sequence

```cpp
void setup() {
    // 1. Hardware initialization
    componentInit();

    // 2. Create initial state
    AppState state;
    state.currentState = State::BOOT;

    // 3. Load EEPROM (if valid)
    Settings savedSettings;
    if (eepromHandler.loadSettings(savedSettings)) {
        state.targetVoltage = savedSettings.targetVoltage;
        state.targetCurrent = savedSettings.targetCurrent;
        Serial.println("Loaded settings from EEPROM");
    } else {
        Serial.println("Using default settings");
        // Defaults already set in AppState initializers
    }

    // 4. Enter main loop
    while (1) {
        loop(state);
    }
}
```

## Summary

- **Load:** Once at boot, before entering main loop
- **Save:** Side effect in main loop, debounced
- **Storage:** Flash EEPROM (4KB available)
- **Persistence:** Survives power cycles
- **CRC Protected:** Invalid data detected and ignored
