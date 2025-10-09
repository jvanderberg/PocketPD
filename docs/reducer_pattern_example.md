# Reducer Pattern Example

## The Flow

```
Hardware Event → Action → Reducer → New State → Side Effects → Hardware
```

## Example: User Presses Output Button

### Step 1: Detect Hardware Event
```cpp
void loop() {
    static AppState state;  // Current state

    // Poll button (in real code, this happens in button library)
    if (button_output.isButtonPressed() == 1) {
        // Create action
        Action action = Action::outputButtonPressed();

        // Step 2: Run reducer (pure function, no side effects)
        AppState newState = reduce(state, action);

        // Step 3: Only process if state changed
        if (newState.dirty(state)) {
            // Apply side effects (GPIO, I2C, EEPROM)
            SideEffects::apply(state, newState);

            // Render view (OLED)
            render(newState);
        }

        // Step 4: Commit new state
        state = newState;
    }
}
```

### What Happens Inside:

#### Reducer (Pure Logic):
```cpp
AppState reduce(const AppState& state, const Action& action) {
    AppState next = state;  // Copy

    if (action.type == ActionType::OUTPUT_BUTTON_PRESSED) {
        next.outputEnabled = !state.outputEnabled;  // Toggle
    }

    return next;  // State says "output should be ON"
}
```

#### Side Effects (Hardware):
```cpp
void SideEffects::apply(const AppState& prevState, const AppState& newState) {
    // Did output state change?
    if (prevState.outputEnabled != newState.outputEnabled) {
        // YES - write to GPIO pin
        digitalWrite(pin_output_Enable, newState.outputEnabled ? HIGH : LOW);
    }
}
```

## Key Benefits

### 1. Testable Reducer
```cpp
// Test without any hardware
void test_output_toggle() {
    AppState state;
    state.outputEnabled = false;

    Action action = Action::outputButtonPressed();
    AppState newState = reduce(state, action);

    assert(newState.outputEnabled == true);  // Pass!
}
```

### 2. Separation of Concerns
- **Reducer:** "What should the state be?"
- **Side Effects:** "Make hardware match the state"

### 3. Predictable State Updates
```cpp
// State is never modified directly
state.outputEnabled = true;  // ❌ NEVER do this

// State only changes via reducer
state = reduce(state, action);  // ✅ ALWAYS do this
```

### 4. Easy Debugging
```cpp
void loop() {
    AppState newState = reduce(state, action);

    // Log state changes
    if (state.outputEnabled != newState.outputEnabled) {
        Serial.print("Output changed: ");
        Serial.print(state.outputEnabled);
        Serial.print(" → ");
        Serial.println(newState.outputEnabled);
    }

    SideEffects::apply(state, newState);
    state = newState;
}
```

## Full Example: Encoder Rotation

```cpp
void loop() {
    static AppState state;

    // Step 1: Check for encoder rotation
    int8_t delta = encoder.getDirection();
    if (delta != 0) {
        // Step 2: Create action
        Action action = Action::encoderRotated(delta);

        // Step 3: Reduce
        AppState newState = reduce(state, action);
        // newState.targetVoltage = 5000 + 100 = 5100

        // Step 4: Side effects
        SideEffects::apply(state, newState);
        // Calls: usbpd.setSupplyVoltageCurrent(5100, 1000)

        // Step 5: Commit
        state = newState;
    }
}
```

## Handling Multiple Actions Per Loop

```cpp
void loop() {
    static AppState state;

    // Collect all actions this frame
    Action actions[8];
    int actionCount = 0;

    // Check encoder
    int8_t delta = encoder.getDirection();
    if (delta != 0) {
        actions[actionCount++] = Action::encoderRotated(delta);
    }

    // Check buttons
    if (button_output.isButtonPressed()) {
        actions[actionCount++] = Action::outputButtonPressed();
    }

    // Check timers
    if (timerFlag0) {
        actions[actionCount++] = Action::timer33msElapsed();
        timerFlag0 = false;
    }

    // Process all actions
    AppState newState = state;
    for (int i = 0; i < actionCount; i++) {
        newState = reduce(newState, actions[i]);
    }

    // Apply side effects once
    SideEffects::apply(state, newState);

    // Commit
    state = newState;
}
```

## Memory Usage

```
Stack per loop iteration:
- state: 120 bytes (static, persists)
- action: 28 bytes (temporary)
- newState: 120 bytes (temporary, RVO optimized)
- Total peak: ~268 bytes (out of 4KB stack)
```

## No Heap Allocation

✅ All stack-based
✅ No `new`/`delete`
✅ No dynamic containers
✅ Safe for embedded real-time systems
