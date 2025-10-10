# EEPROM State Loading

## Overview

PocketPD persists user settings (voltage, current, menu position) to EEPROM so they survive power cycles. The Redux architecture handles this through:
- **Loading**: Once at boot, directly into initial state
- **Saving**: Automatically via side effects, debounced to prevent flash wear

## What Gets Saved

```cpp
struct Settings {
    uint32_t crc;              // CRC32 checksum for validation
    int32_t targetVoltage;     // Target voltage in mV
    int32_t targetCurrent;     // Target current in mA
    int32_t menuPosition;      // Last selected menu item
};
```

**File**: `include/EEPROMHandler.h`

**Size**: 16 bytes total (4 bytes × 4 fields)

**Storage**: RP2040 flash EEPROM (4KB available)

## Loading on Boot

Settings are loaded **once** during `setup()`, before entering the main loop.

**Location**: `src/main.cpp` in `setup()`

```cpp
void setup() {
    // 1. Initialize hardware
    Serial.begin(115200);
    hw.init();
    EEPROM.begin(EEPROM_SIZE);

    // 2. Create initial state
    currentState.currentState = State::BOOT;
    currentState.startTime = millis();

    // 3. Load settings from EEPROM
    Settings loadedSettings;
    if (hw.eepromHandler.loadSettings(loadedSettings)) {
        // Valid settings found - populate state
        currentState.targetVoltage = loadedSettings.targetVoltage;
        currentState.targetCurrent = loadedSettings.targetCurrent;
        currentState.menuPosition = loadedSettings.menuPosition;

        Logger::printf("Settings loaded from EEPROM: V=%dmV, I=%dmA, Menu=%d\n",
                      loadedSettings.targetVoltage,
                      loadedSettings.targetCurrent,
                      loadedSettings.menuPosition);
    } else {
        // Invalid/missing settings - use defaults from AppState initialization
        Logger::println("Invalid settings in EEPROM. Using default settings");
        // currentState.targetVoltage = 5000 (already set in AppState constructor)
        // currentState.targetCurrent = 1000
        // currentState.menuPosition = 0
    }

    // 4. Enter main loop
}
```

**Why load directly (not via action)?**
- EEPROM is only loaded once at startup
- Not a recurring event that needs to flow through reducer
- Simpler to initialize state directly before entering main loop
- Matches Redux pattern: initial state setup happens outside the event loop

## Saving (Side Effect)

Settings are saved **automatically** when relevant state changes, with debouncing to prevent excessive flash writes.

**Location**: `src/SideEffects.cpp` in `handleEEPROMSave()`

### Trigger Conditions

Save is triggered when **any** of these fields change:
- `targetVoltage`
- `targetCurrent`
- `menuPosition`

**AND** the state is in a "normal" mode:
- `State::NORMAL_PPS`
- `State::NORMAL_PDO`
- `State::NORMAL_QC`

### Debouncing Strategy

The save operation uses a **two-stage debounce**:

1. **Immediate capture**: When settings change, capture a snapshot immediately
2. **Delayed write**: Wait 2 seconds before actually writing to EEPROM

This prevents flash wear when users are rapidly adjusting voltage/current.

```cpp
void SideEffects::handleEEPROMSave(const AppState& prevState, const AppState& newState) {
    static AppState pendingState;
    static uint32_t lastUpdateTime = 0;
    static bool hasPendingSave = false;
    static uint32_t lastSavedVersion = 0;

    // Check if we're in a state where we should save
    if (newState.currentState != State::NORMAL_PPS &&
        newState.currentState != State::NORMAL_PDO &&
        newState.currentState != State::NORMAL_QC) {
        return;  // Don't save in MENU, HELP, BOOT, etc.
    }

    // Check if relevant settings changed
    if (prevState.targetVoltage != newState.targetVoltage ||
        prevState.targetCurrent != newState.targetCurrent ||
        prevState.menuPosition != newState.menuPosition) {

        // Capture the state immediately
        pendingState = newState;
        lastUpdateTime = millis();
        hasPendingSave = true;
    }

    // Check if enough time has elapsed (2 second debounce)
    if (hasPendingSave && (millis() - lastUpdateTime >= EEPROM_SAVE_INTERVAL)) {
        // Only save if we haven't already saved this exact state version
        if (pendingState.version != lastSavedVersion) {
            Settings settings;
            settings.targetVoltage = pendingState.targetVoltage;
            settings.targetCurrent = pendingState.targetCurrent;
            settings.menuPosition = pendingState.menuPosition;

            if (hw.eepromHandler.saveSettings(settings)) {
                hasPendingSave = false;
                lastSavedVersion = pendingState.version;
                Logger::println("Settings saved to EEPROM");
            }
        }
    }
}
```

**Key features**:
- ✅ Captures settings immediately when they change
- ✅ Waits 2 seconds before writing to flash
- ✅ If settings change again during wait, updates the pending snapshot
- ✅ Tracks version numbers to avoid duplicate saves
- ✅ Automatically called from `SideEffects::apply()` on every state change

### EEPROM Save Interval

```cpp
static constexpr uint32_t EEPROM_SAVE_INTERVAL = 2000;  // 2 seconds
```

**File**: `src/SideEffects.cpp`

## Data Flow

### Boot Sequence

```
Power On
    ↓
setup()
    ↓
Hardware::init()
    ↓
EEPROM.begin()
    ↓
eepromHandler.loadSettings(settings)
    ↓
CRC check valid?
    ↓YES                    ↓NO
currentState.targetVoltage   Use defaults
    = settings.targetVoltage     (5000mV, 1000mA)
currentState.targetCurrent
    = settings.targetCurrent
currentState.menuPosition
    = settings.menuPosition
    ↓
Enter main loop with loaded state
```

### Save Sequence

```
User adjusts voltage
    ↓
dispatch(Action::encoderRotated(delta))
    ↓
reduce() → new state (targetVoltage changed)
    ↓
SideEffects::apply(prev, next)
    ↓
handleEEPROMSave() detects change
    ↓
Capture snapshot (pendingState = next)
    ↓
Start 2-second timer
    ↓
[User continues adjusting...]
    ↓
Update snapshot on each change
    ↓
2 seconds elapse, no more changes
    ↓
eepromHandler.saveSettings(pendingState)
    ↓
Settings persisted to flash
```

## Error Handling

### Invalid CRC on Load

If EEPROM data is corrupted (invalid CRC32):

```cpp
if (hw.eepromHandler.loadSettings(loadedSettings)) {
    // Valid settings
} else {
    // CRC failed or EEPROM uninitialized
    Logger::println("Invalid settings in EEPROM. Using default settings");
    // State keeps default values from AppState initialization
}
```

The system continues with defaults - no error state required.

### Save Failure

If `saveSettings()` returns false:

```cpp
if (hw.eepromHandler.saveSettings(settings)) {
    hasPendingSave = false;
    Logger::println("Settings saved to EEPROM");
} else {
    // Save failed - try again on next state change
    Logger::println("Failed to save settings");
}
```

The pending save remains active and will retry on the next state change.

## When Settings Are Applied

### Menu Position

Used during state transition from `CAPDISPLAY` to initial state:

```cpp
// In StateReducer.cpp, STATE_TIMEOUT case
if (state.currentState == State::CAPDISPLAY && elapsed >= TIMEOUT) {
    if (state.numMenuItems > 0 && state.menuPosition < state.numMenuItems) {
        selectMenuItem(next, state, timestamp);  // Uses saved menuPosition
    }
}
```

The saved menu position determines which power profile is selected on boot.

### Voltage/Current

Applied when entering `NORMAL_PPS` state:

```cpp
// In SideEffects.cpp, handleStateTransition()
if (newState.currentState == State::NORMAL_PPS) {
    // targetVoltage and targetCurrent already loaded from EEPROM
    // Just validate and apply to hardware
    hw.usbpd.setSupplyVoltageCurrent(newState.targetVoltage, newState.targetCurrent);
}
```

## Flash Wear Prevention

### Debouncing Effectiveness

**Without debouncing**: If user adjusts voltage 100 times over 10 seconds:
- **100 EEPROM writes** → significant flash wear

**With 2-second debouncing**: Same scenario:
- **1 EEPROM write** (after user stops adjusting)

### Flash Endurance

RP2040 flash specification:
- **Endurance**: ~100,000 erase/write cycles per sector
- **Sector size**: 4KB

With debouncing:
- Typical write frequency: 1 write per adjustment session
- Expected lifetime: Years of normal use

## Testing

### Unit Tests

**File**: `test/test_eeprom/test_eeprom.cpp`

```cpp
void test_settings_save_and_load() {
    Settings saved;
    saved.targetVoltage = 12000;  // 12V
    saved.targetCurrent = 3000;   // 3A
    saved.menuPosition = 2;

    TEST_ASSERT_TRUE(eepromHandler.saveSettings(saved));

    Settings loaded;
    TEST_ASSERT_TRUE(eepromHandler.loadSettings(loaded));

    TEST_ASSERT_EQUAL(12000, loaded.targetVoltage);
    TEST_ASSERT_EQUAL(3000, loaded.targetCurrent);
    TEST_ASSERT_EQUAL(2, loaded.menuPosition);
}

void test_invalid_crc_returns_false() {
    // Corrupt EEPROM data
    EEPROM.write(0, 0xFF);

    Settings loaded;
    TEST_ASSERT_FALSE(eepromHandler.loadSettings(loaded));
}
```

## Common Scenarios

### First Boot (No Settings)

1. EEPROM is empty/invalid
2. `loadSettings()` returns false
3. State uses defaults: 5V, 1A, menu position 0
4. User adjusts to 12V, 2A
5. After 2 seconds, settings saved to EEPROM

### Subsequent Boot

1. EEPROM contains valid settings: 12V, 2A, menu position 2
2. `loadSettings()` returns true
3. State initialized with saved values
4. System boots to the saved power profile

### Rapid Adjustments

1. User spins encoder from 5V → 6V → 7V → 8V (over 1 second)
2. Each rotation triggers state change
3. `handleEEPROMSave()` captures each change but doesn't write
4. Timer keeps resetting with each new change
5. User stops at 8V
6. After 2 seconds of no changes, 8V is saved

### Menu Position Persistence

1. User selects "PDO: 12V @ 3A" (menu position 2)
2. Presses encoder to select it
3. Transitions to NORMAL_PDO state
4. `menuPosition = 2` saved to EEPROM
5. On next boot, menu position 2 is restored
6. System auto-selects the same PDO profile

## Summary

| Aspect | Implementation |
|--------|---------------|
| **Load** | Once at boot in `setup()` |
| **Save** | Side effect, auto-triggered on state change |
| **Debounce** | 2 seconds |
| **Storage** | RP2040 flash EEPROM (4KB) |
| **Validation** | CRC32 checksum |
| **Size** | 16 bytes |
| **Fields** | Voltage, Current, Menu Position |
| **Wear Prevention** | Two-stage debouncing |
| **Error Handling** | Graceful fallback to defaults |

The EEPROM system is **fully automatic** - developers don't need to manually trigger saves. Just update state through actions, and persistence happens automatically with proper debouncing.
