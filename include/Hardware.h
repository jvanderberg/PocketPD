#ifndef HARDWARE_H
#define HARDWARE_H

#include <Arduino.h>
#include <INA226.h>
#include <AP33772_PocketPD.h>
#include <U8g2lib.h>
#include <RotaryEncoder.h>
#include <Button.h>
#include <Menu.h>
#include <EEPROMHandler.hpp>
#include <PocketPDPinOut.h>

/**
 * @brief Global hardware singleton
 *
 * All hardware objects live here. Initialized once at startup.
 * Accessed globally via Hardware::get()
 */
class Hardware {
public:
    // Sensors
    INA226 ina226;
    AP33772 usbpd;

    // Display
    U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2;

    // Input devices
    static RotaryEncoder encoder;  // Static because used in ISR
    Button button_encoder;
    Button button_output;
    Button button_selectVI;

    // Menu
    Menu menu;

    // EEPROM
    EEPROMHandler eepromHandler;

    /**
     * @brief Get the singleton instance
     */
    static Hardware& get() {
        static Hardware instance;
        return instance;
    }

    /**
     * @brief Initialize all hardware
     */
    void init();

private:
    // Private constructor (singleton pattern)
    Hardware();

    // Delete copy constructor and assignment
    Hardware(const Hardware&) = delete;
    Hardware& operator=(const Hardware&) = delete;
};

#endif // HARDWARE_H
