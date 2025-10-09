#include "Hardware.h"

// Static members
RotaryEncoder Hardware::encoder(pin_encoder_A, pin_encoder_B, RotaryEncoder::LatchMode::FOUR3);

/**
 * @brief Private constructor - initializes all hardware objects
 */
Hardware::Hardware()
    : ina226(0x40),
      u8g2(U8G2_R0, U8X8_PIN_NONE),
      button_encoder(pin_encoder_SW),
      button_output(pin_button_outputSW),
      button_selectVI(pin_button_selectVI),
      menu(&u8g2, &usbpd, &encoder, &button_encoder, &button_output, &button_selectVI),
      eepromHandler()
{
    // Objects constructed, but not initialized yet
    // Call init() to actually initialize hardware
}

/**
 * @brief Initialize all hardware peripherals
 */
void Hardware::init() {
    // I2C
    Wire.setSDA(pin_SDA);
    Wire.setSCL(pin_SCL);

    // Encoder interrupts
    attachInterrupt(digitalPinToInterrupt(pin_encoder_A),
                   []() { Hardware::encoder.tick(); },
                   CHANGE);
    attachInterrupt(digitalPinToInterrupt(pin_encoder_B),
                   []() { Hardware::encoder.tick(); },
                   CHANGE);

    // Buttons
    pinMode(pin_button_outputSW, INPUT_PULLUP);
    pinMode(pin_button_selectVI, INPUT_PULLUP);

    button_encoder.setDebounceTime(50);
    button_output.setDebounceTime(50);
    button_selectVI.setDebounceTime(50);

    // Output control
    pinMode(pin_output_Enable, OUTPUT);
    digitalWrite(pin_output_Enable, LOW);

    // Display
    u8g2.begin();

    // Current sensor
    ina226.begin();
    #ifdef HW1_0
    ina226.configure(0.01023, 0.25, 6.4, 9972);
    #endif
    #ifdef HW1_1
    ina226.configure(0.00528, 0.25, 10.4, 9972);
    #endif

    // USB-PD
    usbpd.begin();

    // EEPROM
    eepromHandler.begin();

    Serial.println("Hardware initialized");
}
