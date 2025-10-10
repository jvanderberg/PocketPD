# Test Mode

Test mode allows you to run the PocketPD firmware on hardware without a USB-PD power source (e.g., when connected to a computer via USB for development).

## What Test Mode Does

When `TEST_MODE` is enabled:

### 1. Fake Menu Items

Creates a simulated menu with **8 items** to test all features including menu scrolling:

| Item | Type | Voltage | Current | Purpose |
|------|------|---------|---------|---------|
| 1 | PDO | 5V | 3A | Standard USB-PD |
| 2 | PDO | 9V | 3A | Quick Charge voltage |
| 3 | PDO | 12V | 3A | Laptop voltage |
| 4 | PDO | 15V | 3A | Laptop voltage |
| 5 | PDO | 20V | 3A | Max USB-PD voltage |
| 6 | PPS | 3.3V-11V | 5A | Low voltage PPS range |
| 7 | PPS | 3.3V-21V | 5A | Full PPS range |
| 8 | Help | - | - | Help menu item |

**Code location**: `src/main.cpp` in `loadMenuItems()`

This configuration tests:
- Menu scrolling (more than 7 items)
- PDO selection and display
- PPS voltage/current adjustment
- Help menu functionality
- Menu wrapping behavior

### 2. Simulated Sensors

Sensor readings mirror target values so you can verify display logic without actual hardware:

```cpp
// In main.cpp loop()
#ifdef TEST_MODE
    float ina_voltage = currentState.targetVoltage;
    float ina_current = currentState.outputEnabled ? currentState.targetCurrent : 0;
    float usbpd_voltage = currentState.targetVoltage;
    int temp = 25;  // Fixed 25°C
#endif
```

**Behavior**:
- **Voltage**: Always equals `targetVoltage`
- **Current**: Equals `targetCurrent` when output enabled, 0 when disabled
- **Temperature**: Fixed at 25°C
- **USB-PD voltage**: Mirrors target voltage

This allows testing:
- Display modes (Normal, Energy, Chart)
- CV/CC mode detection
- Energy accumulation (Wh/Ah)
- Chart graphing
- Output enable/disable visual feedback

### 3. Disabled Hardware Control

USB-PD commands and GPIO control are bypassed with logging:

```cpp
// In SideEffects.cpp
#ifdef TEST_MODE
    Logger::println("  (TEST MODE - GPIO not toggled)");
#endif

#ifdef TEST_MODE
    Logger::println("  (TEST MODE - USB-PD not commanded)");
#endif
```

**What's disabled**:
- GPIO output enable pin (no actual power switching)
- USB-PD I2C communication (no commands to AP33772 chip)
- INA226 sensor reads (fake values used instead)

**What still works**:
- All UI rendering and state transitions
- EEPROM save/load
- Button and encoder input
- Energy calculation (with fake sensor data)
- Serial logging

### 4. Test Mode Indicator

The boot screen shows **"TEST MODE"** to distinguish from production builds:

```cpp
#ifdef TEST_MODE
    hw.u8g2.clearBuffer();
    hw.u8g2.setFont(u8g2_font_profont12_tr);
    hw.u8g2.drawStr(0, 20, "TEST MODE");
    hw.u8g2.drawStr(0, 40, "Connect serial");
    hw.u8g2.drawStr(0, 60, "Press any button");
    hw.u8g2.sendBuffer();
#endif
```

Version string also indicates test mode: **`0.9.9-TEST`**

## Building Test Mode Firmware

### For HW1_1 (Current Hardware)

```bash
# Build test mode firmware
pio run -e HW1_1_test

# Build and upload
pio run -e HW1_1_test -t upload
```

### For HW1_0 (Legacy Hardware)

```bash
# Build test mode firmware
pio run -e HW1_0_test

# Build and upload
pio run -e HW1_0_test -t upload
```

### Build Environments

Test mode environments are defined in `platformio.ini`:

```ini
[env:HW1_1_test]
extends = env:HW1_1
build_flags =
    ${env:HW1_1.build_flags}
    -DTEST_MODE              ; Enable test mode
    -DVERSION=\"0.9.9-TEST\"  ; Version identifier

[env:HW1_0_test]
extends = env:HW1_0
build_flags =
    ${env:HW1_0.build_flags}
    -DTEST_MODE
    -DVERSION=\"0.9.9-TEST\"
```

The `-DTEST_MODE` flag is checked throughout the codebase with `#ifdef TEST_MODE`.

## Using Test Mode

### Setup

1. **Build and flash** test mode firmware:
   ```bash
   pio run -e HW1_1_test -t upload
   ```

2. **Connect to serial monitor**:
   ```bash
   pio device monitor
   ```

3. **Boot sequence**: Device shows "TEST MODE" screen, press any button to continue

### What You Can Test

#### UI and Navigation
- ✅ Boot sequence and state transitions
- ✅ Menu scrolling (8 items, only 7 visible)
- ✅ Menu item selection (encoder click)
- ✅ Help menu with scrollable text
- ✅ Long press behaviors (V/I button → menu)

#### Power Adjustment (PPS mode)
- ✅ Voltage adjustment with encoder
- ✅ Current adjustment with encoder
- ✅ Fine/coarse increment switching (encoder click)
- ✅ V/I mode switching (V/I button)
- ✅ Display mode cycling (encoder when not adjusting)

#### Display Modes
- ✅ Normal mode: V, I, Power, CV/CC indicator
- ✅ Energy mode: Wh, Ah, Runtime display
- ✅ Chart mode: Voltage/current graphing over time

#### Output Control
- ✅ Output enable/disable (Output button)
- ✅ Animated chevron when output enabled
- ✅ Energy accumulation when output enabled
- ✅ Chart sampling (5 second intervals)

#### State Persistence
- ✅ EEPROM save (2 second debounce)
- ✅ Settings loaded on next boot
- ✅ Menu position persistence

### Serial Output Examples

**Output Enable**:
```
Output ENABLED
  (TEST MODE - GPIO not toggled)
```

**Power Supply Change**:
```
Power supply change: 12000mV @ 2000mA
  (TEST MODE - USB-PD not commanded)
```

**EEPROM Operations**:
```
Settings loaded from EEPROM: V=12000mV, I=2000mA, Menu=2
Settings saved to EEPROM
```

**State Transitions**:
```
Transitioning from CAPDISPLAY to NORMAL_PPS
Selected Help
Transitioning from MENU to HELP
```

## Limitations of Test Mode

### What's NOT Tested

Since test mode uses fake sensor data, you cannot test:

❌ **Real voltage/current regulation**
- CV/CC mode transitions are simulated
- Actual power delivery behavior
- Current limiting behavior

❌ **Hardware communication**
- USB-PD negotiation
- I2C sensor readings
- GPIO output switching

❌ **Real-world edge cases**
- Power supply disconnection
- Overcurrent protection
- Temperature monitoring

### When You Need Real Hardware

For these scenarios, use **normal mode** with actual USB-PD power supply:
- Validating power regulation accuracy
- Testing load response
- Verifying USB-PD negotiation
- Checking thermal behavior
- Production testing

## Normal Mode

To build normal (production) firmware **without** test mode:

### For HW1_1
```bash
# Build normal firmware
pio run -e HW1_1

# Upload normal firmware
pio run -e HW1_1 -t upload
```

### For HW1_0
```bash
# Build normal firmware
pio run -e HW1_0

# Upload normal firmware
pio run -e HW1_0 -t upload
```

Normal mode:
- Shows startup logo instead of "TEST MODE" screen
- Reads real sensor values from INA226
- Commands USB-PD chip (AP33772) for power negotiation
- Toggles GPIO output enable pin
- Version string: **`0.9.9`** (without `-TEST` suffix)

## Development Workflow

### Typical Development Cycle

1. **Develop features** in test mode:
   ```bash
   pio run -e HW1_1_test -t upload
   pio device monitor
   ```

2. **Test UI/logic** without hardware dependencies

3. **Validate with hardware** in normal mode:
   ```bash
   pio run -e HW1_1 -t upload
   ```

4. **Iterate** as needed

### When to Use Test Mode

✅ **Use test mode for**:
- UI development and refinement
- State machine logic testing
- Menu navigation testing
- Display mode development
- Energy calculation validation
- EEPROM persistence testing
- Serial debugging without power supply

✅ **Use normal mode for**:
- Power delivery validation
- USB-PD negotiation testing
- Sensor calibration
- Real-world behavior verification
- Production builds

## Code Organization

Test mode is implemented via conditional compilation:

```cpp
// Pattern used throughout codebase
#ifdef TEST_MODE
    // Test mode behavior (fake data, logging)
#else
    // Normal mode behavior (real hardware)
#endif
```

**Files with test mode code**:
- `src/main.cpp`: Fake menu items, fake sensors
- `src/SideEffects.cpp`: Disabled GPIO/I2C with logging
- `platformio.ini`: Build environment definitions

**Files unaffected by test mode**:
- `src/StateReducer.cpp`: Pure logic, hardware-agnostic
- `include/views/*.h`: Pure rendering, hardware-agnostic
- `test/`: Unit tests run natively, not on device
