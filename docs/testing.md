# Testing

PocketPD uses a comprehensive testing strategy with native unit tests and on-device test mode.

## Overview

- **Native unit tests**: Test pure logic (reducer, views) on your development machine
- **Integration tests**: Test multi-step interactions with test harness (has its own dispatch)
- **Test mode**: Test full system behavior on hardware without USB-PD power supply

## Native Unit Tests

### What Gets Tested

Native tests run on your development machine (not on the RP2040) and validate:

1. **State reducer logic** (`test/test_reducer/`)
   - State transitions
   - Action handling
   - Edge cases and boundary conditions

2. **View rendering** (`test/test_renderer/`)
   - Display output correctness
   - Menu rendering
   - Help screen display

3. **Integration flows** (`test/test_integration/`)
   - Multi-step user interactions
   - State + rendering combined
   - End-to-end scenarios using test harness

### Running Tests

```bash
# Run all native tests
pio test -e test_native

# Run specific test suite
pio test -e test_native -f test_reducer
pio test -e test_native -f test_renderer
pio test -e test_native -f test_integration

# Verbose output
pio test -e test_native -v
```

### Test Framework

Tests use **Unity** test framework (built into PlatformIO):

```cpp
#include <unity.h>

void test_encoder_scrolls_menu() {
    // Arrange
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 5;
    state.menuPosition = 2;

    // Act
    Action action = Action::encoderRotated(1);
    AppState next = reduce(state, action);

    // Assert
    TEST_ASSERT_EQUAL(1, next.menuPosition);  // Scrolled up
    TEST_ASSERT_EQUAL(State::MENU, next.currentState);
}

void setUp() {
    // Runs before each test
}

void tearDown() {
    // Runs after each test
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_encoder_scrolls_menu);
    // ... more tests
    UNITY_END();
}
```

### Test Structure

```
test/
├── test_reducer/
│   ├── test_reducer.cpp        # State machine logic tests
│   └── test_helpers.h          # Shared test utilities
├── test_renderer/
│   ├── test_renderer.cpp       # View rendering tests
│   └── MockU8G2.h              # Mock display for testing
└── test_eeprom/
    └── test_eeprom.cpp         # EEPROM handler tests
```

### Writing New Tests

#### Testing State Transitions

```cpp
void test_long_press_vi_goes_to_menu() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;

    Action action = Action::selectVIButtonLongPressed();
    AppState next = reduce(state, action);

    TEST_ASSERT_EQUAL(State::MENU, next.currentState);
    TEST_ASSERT_FALSE(next.outputEnabled);  // Output disabled when entering menu
}
```

#### Testing View Output

```cpp
void test_menu_shows_pps_item() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 1;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].voltage_mv = 3300;
    state.menuItems[0].maxVoltage_mv = 21000;
    state.menuItems[0].maxCurrent_ma = 5000;

    MockU8G2 display;
    ViewManager<MockU8G2> viewManager;
    viewManager.render(state, display);

    TEST_ASSERT_TRUE(display.contains("PPS"));
    TEST_ASSERT_TRUE(display.contains("3.3V"));
    TEST_ASSERT_TRUE(display.contains("21V"));
}
```

#### Testing Edge Cases

```cpp
void test_menu_wraps_around() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 5;
    state.menuPosition = 0;

    // Scroll up from first item
    Action action = Action::encoderRotated(1);
    AppState next = reduce(state, action);

    TEST_ASSERT_EQUAL(4, next.menuPosition);  // Wrapped to last item
}
```

### Mock Objects

#### MockU8G2 Display

The mock display captures all rendering calls for verification:

```cpp
class MockU8G2 {
public:
    std::vector<std::string> renderedText;

    void clearBuffer() { renderedText.clear(); }
    void drawStr(int x, int y, const char* str) {
        renderedText.push_back(str);
    }
    void print(const char* str) {
        renderedText.push_back(str);
    }

    bool contains(const std::string& text) {
        for (const auto& rendered : renderedText) {
            if (rendered.find(text) != std::string::npos) {
                return true;
            }
        }
        return false;
    }
};
```

## Integration Tests

Integration tests validate multi-step user interactions using a test harness that mimics the real dispatch loop.

### Test Harness

The `TestHarness` class (`test/test_integration/`) provides:

```cpp
class TestHarness {
    void dispatch(const Action& action);  // Reduces state and auto-renders
    const AppState& getState() const;     // Get current state
    const MockU8G2& getDisplay() const;   // Get rendered output
    void setupNormalPPSState();           // Helper for common setup
};
```

**Key feature**: The test harness has its own `dispatch()` function that:
1. Reduces state with the action
2. Automatically renders if state changed
3. Captures display output for assertions

This matches production behavior where dispatch → reduce → render.

### Writing Integration Tests

Integration tests verify complete user flows:

```cpp
void test_user_can_adjust_voltage() {
    TestHarness harness;
    harness.setupNormalPPSState();  // Start in NORMAL_PPS

    // User presses V/I button to start adjusting voltage
    harness.dispatch(Action::selectVIButtonPressed());
    TEST_ASSERT_EQUAL(VOLTAGE_ADJUST, harness.getState().supply_adjust_mode);

    // User rotates encoder to increase voltage
    harness.dispatch(Action::encoderRotated(-1));  // -1 = increase
    TEST_ASSERT_EQUAL(6000, harness.getState().targetVoltage);  // 5000 + 1000

    // User clicks encoder to change increment
    harness.dispatch(Action::encoderButtonPressed());
    TEST_ASSERT_EQUAL(1, harness.getState().voltageIncrementIndex);  // Now 100mV

    // User rotates encoder again
    harness.dispatch(Action::encoderRotated(-1));
    TEST_ASSERT_EQUAL(6100, harness.getState().targetVoltage);  // 6000 + 100
}
```

### Multi-Step Scenarios

```cpp
void test_complete_boot_to_output_flow() {
    TestHarness harness;

    // Boot sequence
    MenuItem items[2];
    items[0].isPPS = true;
    items[0].voltage_mv = 3300;
    items[0].maxVoltage_mv = 21000;
    items[0].maxCurrent_ma = 5000;
    items[1].isHelp = true;

    harness.dispatch(Action::menuItemsLoaded(items, 2, false));

    // Skip boot screens
    harness.dispatch(Action::encoderButtonPressed());
    TEST_ASSERT_EQUAL(State::NORMAL_PPS, harness.getState().currentState);

    // Enable output
    harness.dispatch(Action::outputButtonPressed());
    TEST_ASSERT_TRUE(harness.getState().outputEnabled);

    // Verify display shows output enabled
    TEST_ASSERT_TRUE(harness.getDisplay().contains("enabled indicator"));
}
```

### Verifying Display Output

The test harness captures all rendering:

```cpp
void test_menu_displays_all_items() {
    TestHarness harness;

    // Load menu with multiple items
    MenuItem items[3];
    items[0].isPPS = false;
    items[0].voltage_mv = 5000;
    items[1].isPPS = true;
    items[1].voltage_mv = 3300;
    items[1].maxVoltage_mv = 21000;
    items[2].isHelp = true;

    harness.dispatch(Action::menuItemsLoaded(items, 3, false));

    // Go to menu
    harness.dispatch(Action::encoderRotated(1));
    TEST_ASSERT_EQUAL(State::MENU, harness.getState().currentState);

    // Verify all items rendered
    const auto& display = harness.getDisplay();
    TEST_ASSERT_TRUE(display.contains("PDO"));
    TEST_ASSERT_TRUE(display.contains("PPS"));
    TEST_ASSERT_TRUE(display.contains("Help"));
}
```

## Summary

| Test Type | Purpose | When to Use | Location |
|-----------|---------|-------------|----------|
| **Native Unit Tests** | Pure logic validation | Every code change | `test/test_reducer/`, `test/test_renderer/` |
| **Integration Tests** | Multi-step flows with test harness | Complex interactions | `test/test_integration/` |
| **Test Mode** | System behavior without USB-PD | Feature development | On-device (see [TEST_MODE.md](TEST_MODE.md)) |
| **Hardware Validation** | Real USB-PD validation | Before release | Manual checklist |


