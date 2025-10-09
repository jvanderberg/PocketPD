# Test Mode

Test mode allows you to run the PocketPD firmware on hardware without a USB-PD power source (e.g., when connected to a Mac via USB).

## What Test Mode Does

When `TEST_MODE` is enabled:

1. **Fake Menu Items**: Creates a simulated menu with 4 items:
   - 5V @ 3A (PDO)
   - 9V @ 3A (PDO)
   - 3.3V-21V @ 5A (PPS)
   - 20V @ 3A (PDO)

2. **Simulated Sensors**: Sensor readings mirror target values:
   - Voltage = targetVoltage
   - Current = targetCurrent (or 0 when output disabled)
   - Temperature = 25°C

3. **Disabled Hardware Control**:
   - GPIO output enable pin is NOT toggled
   - USB-PD I2C commands are NOT sent
   - Serial messages indicate test mode is active

## Building Test Mode Firmware

```bash
# Build test mode firmware for HW1_1
pio run -e HW1_1_test

# Upload test mode firmware
pio run -e HW1_1_test -t upload
```

## Using Test Mode

1. Flash the test mode firmware to your device
2. Connect via USB to your Mac
3. Open serial monitor to see test mode messages:
   ```bash
   pio device monitor
   ```

You can now:
- Navigate the menu
- Select PDO/PPS profiles
- Adjust voltage/current with encoder
- Toggle output on/off (display only, no actual output)
- Test energy accumulation (with fake sensor data)
- Verify all UI states and transitions

## Serial Output

Test mode adds indicators to serial output:
```
Output ENABLED
  (TEST MODE - GPIO not toggled)

Power supply change: 12000mV @ 2000mA
  (TEST MODE - USB-PD not commanded)
```

## Normal Mode

To build normal (production) firmware without test mode:

```bash
# Build normal firmware for HW1_1
pio run -e HW1_1

# Upload normal firmware
pio run -e HW1_1 -t upload
```

## Version String

Test mode firmware shows version as `0.9.9-TEST` to distinguish it from production builds.
