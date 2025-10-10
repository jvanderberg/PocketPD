# Redux-like Reactive Architecture

## Overview

PocketPD uses a Redux-inspired reactive architecture for state management. This design provides:
- **Predictable state updates**: All state changes flow through a single reducer function
- **Testability**: Pure functions can be tested in isolation
- **Time-travel debugging**: State history can be tracked via version numbers
- **Separation of concerns**: UI rendering, state logic, and side effects are decoupled

## Core Concepts

### 1. Single Source of Truth

All application state lives in a single `AppState` struct (`include/AppState.h`):

```cpp
struct AppState {
    uint32_t version = 0;              // Incremented on every state change
    State currentState;                // Current FSM state (BOOT, MENU, NORMAL_PPS, etc.)
    int targetVoltage = 5000;          // Target voltage in mV
    int targetCurrent = 1000;          // Target current in mA
    bool outputEnabled = false;        // Output on/off
    Supply_Adjust_Mode supply_adjust_mode; // What's being adjusted
    Output_Display_Mode output_display_mode; // Display mode (NORMAL/ENERGY/CHART)
    // ... ~120 bytes total
};
```

The `version` field is automatically incremented on every state change, enabling dirty checking:

```cpp
if (currentState.dirty(previousState)) {
    // State changed, trigger side effects and re-render
}
```

### 2. Actions - What Happened

Actions are immutable events that describe **what happened**, not what to do. They're defined in `include/Action.h`:

```cpp
enum class ActionType {
    ENCODER_ROTATED,              // Encoder was rotated (payload = delta)
    ENCODER_BUTTON_PRESSED,       // Encoder button short press
    OUTPUT_BUTTON_PRESSED,        // Output button short press
    SELECTVI_BUTTON_LONG_PRESSED, // V/I button long press
    SENSORS_READ,                 // Sensor readings available
    TIMER_33MS_ELAPSED,           // 33ms timer tick
    STATE_TIMEOUT,                // State elapsed time exceeded threshold
    // ...
};

struct Action {
    ActionType type;
    ActionPayload payload;
    uint32_t timestamp;  // When this action occurred (millis())

    // Factory methods for type safety
    static Action encoderRotated(int delta);
    static Action sensorsRead(float voltage, float current, float usbpd_voltage, int temp);
    // ...
};
```

Actions are created at the point where events occur:

```cpp
// In main.cpp - encoder rotation detected
int newPos = hw.encoder.getPosition();
if (newPos != currentState.encoder_position) {
    int delta = newPos - currentState.encoder_position;
    dispatch(Action::encoderRotated(delta));
}
```

### 3. Reducer - How State Changes

The reducer is a **pure function** that takes current state + action and returns new state. It never modifies the input state directly.

**Function signature** (`src/StateReducer.cpp`):

```cpp
AppState reduce(const AppState& state, const Action& action);
```

**Key principles:**
- **Pure function**: Same inputs always produce same outputs, no side effects
- **Immutable**: Never modifies `state` parameter, always returns a new copy
- **Single reducer**: All state transitions go through one function
- **Version increment**: Always increments version on state changes

**Pattern:**

```cpp
AppState reduce(const AppState& state, const Action& action) {
    AppState next = state;  // Copy current state
    next.version++;         // Increment version

    switch (action.type) {
        case ActionType::ENCODER_ROTATED: {
            int delta = action.payload.encoderDelta;

            // In MENU state: adjust menu position
            if (state.currentState == State::MENU) {
                next.menuPosition = state.menuPosition - delta;
                // Bounds checking...
                break;
            }

            // In HELP state: scroll help text
            if (state.currentState == State::HELP) {
                next.helpScrollIndex = state.helpScrollIndex - delta;
                break;
            }
            // ... other cases
            break;
        }

        case ActionType::ENCODER_BUTTON_PRESSED: {
            // In MENU state: select current menu item
            if (state.currentState == State::MENU) {
                selectMenuItem(next, state, action.timestamp);
                break;
            }
            break;
        }

        // ... other action types

        default:
            return state;  // No change - return original state
    }

    return next;  // Return updated state with incremented version
}
```

**Important**: If no state change occurs, return the **original state** (not `next`) to keep the version unchanged:

```cpp
if (state.currentState == State::NORMAL_PDO) {
    return state;  // Button disabled in PDO mode - no state change
}
```

### 4. Side Effects - Interacting with the World

Side effects (hardware I/O, display updates, EEPROM writes) are handled **separately** from the reducer in `src/SideEffects.cpp`:

```cpp
void SideEffects::apply(const AppState& oldState, const AppState& newState) {
    Hardware& hw = Hardware::get();

    // Output enable/disable
    if (oldState.outputEnabled != newState.outputEnabled) {
        digitalWrite(pin_output_Enable, newState.outputEnabled ? HIGH : LOW);
    }

    // Request voltage/current from USB-PD chip
    if (oldState.targetVoltage != newState.targetVoltage ||
        oldState.targetCurrent != newState.targetCurrent) {
        hw.usbpd.setSupplyVoltageCurrent(newState.targetVoltage, newState.targetCurrent);
    }

    // EEPROM save (debounced)
    if (newState.currentState == State::NORMAL_PPS ||
        newState.currentState == State::NORMAL_PDO) {
        saveSettingsToEEPROM(newState);
    }

    // ... other side effects
}
```

Side effects are only triggered when state **actually changes** (version incremented).

### 5. Dispatch - The Event Loop

The `dispatch()` function in `main.cpp` ties everything together:

```cpp
void dispatch(const Action& action) {
    previousState = currentState;
    currentState = reduce(currentState, action);  // Get new state

    // Apply side effects if state changed
    if (currentState.dirty(previousState)) {
        SideEffects::apply(previousState, currentState);
        renderRequested = true;  // Schedule re-render
    }
}
```

**Data flow:**

```
User Input/Timer/Sensor
        ↓
   Create Action
        ↓
     dispatch()
        ↓
    reduce() ----→ New State
        ↓
  State changed? (version != previous.version)
        ↓
   YES: Apply side effects + request render
   NO:  Do nothing
```

### 6. View Rendering

Views are **pure** - they only read state and output to display. They never modify state.

**ViewManager** (`include/ViewManager.h`) routes state to the appropriate view:

```cpp
template<typename Display>
class ViewManager {
    void render(const AppState& state, Display& display) {
        switch (state.currentState) {
            case State::BOOT:
                bootView.render(state, display);
                break;
            case State::MENU:
                menuView.render(state, display);
                break;
            case State::NORMAL_PPS:
                normalView.render(state, display);
                break;
            case State::HELP:
                helpView.render(state, display);
                break;
            // ...
        }
    }
};
```

**Individual views** are templates that work with any display type (for testing):

```cpp
template<typename Display>
void render(const AppState& state, Display& display) {
    display.clearBuffer();
    display.setFont(u8g2_font_profont11_tr);

    // Read state, write to display - NO state modification
    sprintf(buffer, "%.2fV", state.vbus_voltage_mv / 1000.0);
    display.drawStr(10, 20, buffer);

    display.sendBuffer();
}
```

## Main Loop Structure

The main loop in `src/main.cpp` is extremely simple:

```cpp
void loop() {
    // 1. Read hardware inputs and dispatch actions
    hw.encoder.tick();
    int newPos = hw.encoder.getPosition();
    if (newPos != currentState.encoder_position) {
        dispatch(Action::encoderRotated(newPos - currentState.encoder_position));
    }

    if (hw.button_encoder.isButtonPressed()) {
        dispatch(Action::encoderButtonPressed());
    }
    // ... other buttons

    // 2. Read sensors periodically
    static unsigned long lastSensorRead = 0;
    if (millis() - lastSensorRead >= 33) {
        float voltage = hw.ina226.getBusVoltage_mV();
        float current = abs(hw.ina226.getCurrent_mA());
        dispatch(Action::sensorsRead(voltage, current, hw.usbpd.readVoltage(), 0));
        lastSensorRead = millis();
    }

    // 3. Check state timeouts
    unsigned long elapsed = millis() - currentState.startTime;
    if (elapsed >= TIMEOUT_THRESHOLD) {
        dispatch(Action::stateTimeout(elapsed));
    }

    // 4. Render if state changed
    if (renderRequested) {
        viewManager.render(currentState, u8g2);
        renderRequested = false;
    }
}
```

## Benefits of This Architecture

### 1. Testability

**Pure reducer is easy to test** - no mocking required:

```cpp
void test_encoder_scrolls_menu() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 5;
    state.menuPosition = 2;

    Action action = Action::encoderRotated(1);
    AppState next = reduce(state, action);

    TEST_ASSERT_EQUAL(1, next.menuPosition);  // Scrolled up
}
```

**Views are testable with mock display**:

```cpp
void test_menu_renderer_shows_help_item() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.menuItems[0].isHelp = true;

    MockU8G2 display;
    MenuView view;
    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("Help"));
}
```

### 2. Predictable State Changes

All state transitions are explicit and traceable:

```
MENU state + ENCODER_BUTTON_PRESSED
    ↓ (reducer)
NORMAL_PPS state (if PPS item selected)
    ↓ (side effect)
USB-PD chip configured
EEPROM saved
Display updated
```

No hidden state mutations - you can always answer "how did we get here?"

### 3. Time-Travel Debugging

Every state has a version number. You can log state snapshots:

```cpp
void dispatch(const Action& action) {
    previousState = currentState;
    currentState = reduce(currentState, action);

    if (currentState.dirty(previousState)) {
        Logger::printf("V%d: %s -> V%d\n",
            previousState.version,
            actionName(action.type),
            currentState.version);
        // Could save state history for replay...
    }
}
```

### 4. Separation of Concerns

- **StateReducer.cpp**: Pure logic, no I/O
- **SideEffects.cpp**: All hardware interactions
- **Views**: Pure rendering, no state mutation
- **main.cpp**: Event loop coordination

Each file has a single, clear responsibility.

## Common Patterns

### Pattern 1: Conditional State Transition

```cpp
case ActionType::ENCODER_BUTTON_PRESSED: {
    // Different behavior based on current state
    if (state.currentState == State::MENU) {
        selectMenuItem(next, state, action.timestamp);
        break;
    }

    if (state.currentState == State::HELP) {
        next.currentState = State::MENU;
        next.startTime = action.timestamp;
        break;
    }

    // ... other states
    break;
}
```

### Pattern 2: No State Change (Return Original)

```cpp
// Button disabled in certain modes
if (state.output_display_mode == OUTPUT_ENERGY) {
    return state;  // Version unchanged, no side effects triggered
}
```

### Pattern 3: Complex State Updates

```cpp
case ActionType::SELECTVI_BUTTON_LONG_PRESSED: {
    next.currentState = State::MENU;
    next.startTime = action.timestamp;

    // Reset multiple related fields
    next.outputEnabled = false;
    next.output_display_mode = OUTPUT_NORMAL;
    next.supply_adjust_mode = ADJUST_NONE;
    next.voltageIncrementIndex = 2;
    next.accumulatedWh = 0.0;
    next.accumulatedAh = 0.0;

    // Clear chart data
    for (int i = 0; i < AppState::CHART_SAMPLES; i++) {
        next.chartVoltage[i] = 0;
        next.chartCurrent[i] = 0;
    }
    break;
}
```

### Pattern 4: Helper Functions (Pure)

Extract complex logic into pure helper functions:

```cpp
static void selectMenuItem(AppState& next, const AppState& state, unsigned long timestamp) {
    const MenuItem& selected = state.menuItems[state.menuPosition];

    if (selected.isHelp) {
        next.currentState = State::HELP;
        next.helpScrollIndex = 0;
    } else if (selected.isPPS) {
        next.currentState = State::NORMAL_PPS;
        // ... set voltage/current
    } else {
        next.currentState = State::NORMAL_PDO;
        // ... set fixed values
    }

    next.startTime = timestamp;
}
```

## File Organization

```
include/
├── Action.h              # Action types, payloads, factory methods
├── AppState.h            # State struct definition
├── ViewManager.h         # Routes state to views
└── views/
    ├── BootView.h        # Pure view for BOOT state
    ├── MenuView.h        # Pure view for MENU state
    ├── NormalView.h      # Pure view for NORMAL states
    ├── HelpView.h        # Pure view for HELP state
    └── ChartView.h       # Pure view for chart display

src/
├── main.cpp              # Event loop, dispatch(), setup()
├── StateReducer.cpp      # Pure reducer function
└── SideEffects.cpp       # Hardware side effects

test/
├── test_reducer/         # Unit tests for reducer logic
└── test_renderer/        # Unit tests for views
```

## Anti-Patterns to Avoid

### ❌ Don't: Modify state in views

```cpp
// BAD - view modifying state
void render(AppState& state, Display& display) {
    state.counter++;  // NEVER DO THIS
}
```

### ❌ Don't: Perform I/O in reducer

```cpp
// BAD - side effect in reducer
case ActionType::OUTPUT_BUTTON_PRESSED: {
    digitalWrite(pin_output_Enable, HIGH);  // NEVER DO THIS
    next.outputEnabled = true;
    break;
}
```

### ❌ Don't: Return modified input state

```cpp
// BAD - modifying input parameter
AppState reduce(const AppState& state, const Action& action) {
    state.version++;  // NEVER DO THIS - state is const&
    return state;
}
```

### ❌ Don't: Dispatch actions from reducer

```cpp
// BAD - reducer causing more actions
case ActionType::MENU_SELECTED: {
    dispatch(Action::sensorsRead(...));  // NEVER DO THIS
    break;
}
```

## Migration from Legacy Code

The legacy `StateMachine.cpp` used an imperative, object-oriented approach with mutable state. The Redux architecture replaces this with:

| Legacy Pattern | Redux Pattern |
|---------------|---------------|
| `state = State::MENU` | `next.currentState = State::MENU` |
| `transitionTo(State::MENU)` | Return new state with `currentState = MENU` |
| `digitalWrite()` in state handler | Side effect triggered by state change |
| `if (button.pressed()) { ... }` in handler | Dispatch action, handle in reducer |
| State handlers call each other | Pure functions, no direct calls |

## Summary

The Redux-like architecture provides:
- ✅ **Single source of truth**: `AppState` struct
- ✅ **Pure state updates**: `reduce(state, action) → newState`
- ✅ **Isolated side effects**: `SideEffects::apply(oldState, newState)`
- ✅ **Pure rendering**: Views read state, write to display
- ✅ **Testability**: Pure functions, no mocking needed
- ✅ **Debuggability**: Version tracking, state history

The entire application is a loop: **Inputs → Actions → Reducer → State → Side Effects → Render**
