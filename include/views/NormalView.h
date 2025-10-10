#ifndef NORMAL_VIEW_H
#define NORMAL_VIEW_H

#include "../AppState.h"

#ifdef UNIT_TEST
#include <stdio.h>
extern const uint8_t* arrow_bitmapallArray[];
extern const uint8_t u8g2_font_profont12_tr[];
extern const uint8_t u8g2_font_profont22_tr[];
extern const uint8_t u8g2_font_profont15_tr[];
#else
#include <U8g2lib.h>
#include <image.h>
#endif

// Cursor positions for blinking underline
static constexpr int voltage_cursor_position[] = {40, 33, 26};
static constexpr int current_cursor_position[] = {41, 34, 27};

/**
 * @brief Normal operating mode view
 *
 * Displays voltage, current, target values (PPS only), CV/CC mode,
 * protocol indicator, and output animation.
 */
class NormalView {
public:
    template<typename Display>
    void render(const AppState& state, Display& display) {
        char buffer[10];

        // Calculate display values
        // Match old behavior: when output disabled, show USB-PD voltage and 0 current
        // When output enabled, show INA226 sensor readings
        float voltage, current;
        if (state.outputEnabled) {
            voltage = state.vbus_voltage_mv / 1000.0;
            current = state.ina_current_ma / 1000.0;
        } else {
            voltage = state.usbpd_voltage_mv / 1000.0;
            current = 0;
        }

        display.clearBuffer();
        display.setFontMode(1);
        display.setBitmapMode(1);

        // Fixed labels
        display.setFont(u8g2_font_profont22_tr);
        display.drawStr(1, 14, "V");
        display.drawStr(1, 47, "A");

        // Protocol indicator
        display.setFont(u8g2_font_profont12_tr);
        switch (state.currentState) {
            case State::NORMAL_PPS:
                display.drawStr(110, 62, "PPS");
                break;
            case State::NORMAL_PDO:
                display.drawStr(110, 62, "PDO");
                break;
            case State::NORMAL_QC:
                display.drawStr(110, 62, "QC3.0");
                break;
            default:
                break;
        }

        // Display voltage/current readings
        display.setFont(u8g2_font_profont22_tr);
        sprintf(buffer, "%.2f", voltage);
        display.drawStr(75 - display.getStrWidth(buffer), 14, buffer);
        sprintf(buffer, "%.2f", current);
        display.drawStr(75 - display.getStrWidth(buffer), 47, buffer);

        // Display target voltage/current (if in PPS mode)
        if (state.currentState == State::NORMAL_PPS) {
            display.setFont(u8g2_font_profont15_tr);
            sprintf(buffer, "%d mV", state.targetVoltage);
            display.drawStr(75 - display.getStrWidth(buffer), 27, buffer);
            sprintf(buffer, "%d mA", state.targetCurrent);
            display.drawStr(75 - display.getStrWidth(buffer), 62, buffer);
        }

        // CV/CC indicator
        display.setFont(u8g2_font_profont12_tr);
        display.drawStr(110, 10, "CV");
        display.drawStr(110, 23, "CC");
        display.setDrawColor(2);
        if (state.supply_mode == MODE_CC) {
            display.drawBox(104, 13, 23, 12); // Highlight CC
        } else {
            display.drawBox(104, 0, 23, 12);  // Highlight CV
        }
        display.setDrawColor(1);

        // Blinking cursor (PPS and QC modes only, and only when actively adjusting)
        if (state.cursorBlink &&
            state.supply_adjust_mode != ADJUST_NONE &&
            (state.currentState == State::NORMAL_PPS || state.currentState == State::NORMAL_QC)) {
            if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
                display.drawLine(voltage_cursor_position[state.voltageIncrementIndex], 28,
                                voltage_cursor_position[state.voltageIncrementIndex] + 5, 28);
            } else if (state.supply_adjust_mode == CURRENT_ADJUST) {
                display.drawLine(current_cursor_position[state.currentIncrementIndex], 63,
                                current_cursor_position[state.currentIncrementIndex] + 5, 63);
            }
        }

        // Animated output arrow
        if (state.outputEnabled) {
            display.drawXBMP(105, 28, 20, 20, arrow_bitmapallArray[state.counter_gif]);
        }

        display.sendBuffer();
    }
};

#endif // NORMAL_VIEW_H
