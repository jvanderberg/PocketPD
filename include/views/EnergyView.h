#ifndef ENERGY_VIEW_H
#define ENERGY_VIEW_H

#include "../AppState.h"

#ifdef UNIT_TEST
#include <stdio.h>
extern const uint8_t* arrow_bitmapallArray[];
extern const uint8_t u8g2_font_profont12_tr[];
extern const uint8_t u8g2_font_profont17_tr[];
#else
#include <U8g2lib.h>
#include <image.h>
#endif

/**
 * @brief Energy tracking view
 *
 * Displays real-time power consumption (W), accumulated energy (Wh),
 * accumulated charge (Ah), and total output time.
 */
class EnergyView {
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
        display.setDrawColor(1);
        display.setFontMode(1);
        display.setBitmapMode(1);

        // Top section - Compact real-time V/A
        display.setFont(u8g2_font_profont12_tr);
        sprintf(buffer, "%.2fV", voltage);
        display.drawStr(2, 10, buffer);
        sprintf(buffer, "%.2fA", current);
        display.drawStr(48, 10, buffer);

        // CV/CC indicator
        if (state.supply_mode == MODE_CC) {
            display.drawStr(94, 10, "CC");
        } else {
            display.drawStr(94, 10, "CV");
        }

        // Animated arrow (only when output is enabled)
        if (state.outputEnabled) {
            display.drawXBMP(108, 0, 20, 20, arrow_bitmapallArray[state.counter_gif]);
        }

        // Total time includes historical + current session (calculated in reducer)
        unsigned long totalSeconds = state.totalOutputTimeSeconds;

        // Format time
        char timeBuffer[10];
        if (totalSeconds < 60) {
            sprintf(timeBuffer, "00:%02lu", totalSeconds);
        } else if (totalSeconds < 3600) {
            sprintf(timeBuffer, "%02lu:%02lu", totalSeconds / 60, totalSeconds % 60);
        } else if (totalSeconds < 86400) {
            unsigned long hours = totalSeconds / 3600;
            unsigned long minutes = (totalSeconds % 3600) / 60;
            sprintf(timeBuffer, "%luh%02lum", hours, minutes);
        } else {
            unsigned long days = totalSeconds / 86400;
            unsigned long hours = (totalSeconds % 86400) / 3600;
            sprintf(timeBuffer, "%lud%02luh", days, hours);
        }

        // Main data section
        display.setFont(u8g2_font_profont17_tr);

        // Left column: Watts
        float watts = voltage * current;
        if (watts >= 100.0) {
            sprintf(buffer, "%.0f", watts);
        } else {
            sprintf(buffer, "%.1f", watts);
        }
        display.drawStr(2, 35, buffer);
        int watts_width = display.getStrWidth(buffer);
        display.drawStr(2 + watts_width + 2, 35, "W");

        // Time
        display.drawStr(2, 55, timeBuffer);

        // Right column: Wh
        double totalWh = state.accumulatedWh;
        if (totalWh < 10.0) {
            sprintf(buffer, "%.2f", totalWh);
        } else if (totalWh < 100.0) {
            sprintf(buffer, "%.1f", totalWh);
        } else {
            sprintf(buffer, "%.0f", totalWh);
        }
        display.drawStr(70, 35, buffer);
        int wh_width = display.getStrWidth(buffer);
        display.drawStr(70 + wh_width + 2, 35, "Wh");

        // Ah
        double totalAh = state.accumulatedAh;
        if (totalAh < 10.0) {
            sprintf(buffer, "%.2f", totalAh);
        } else if (totalAh < 100.0) {
            sprintf(buffer, "%.1f", totalAh);
        } else {
            sprintf(buffer, "%.0f", totalAh);
        }
        display.drawStr(70, 55, buffer);
        int ah_width = display.getStrWidth(buffer);
        display.drawStr(70 + ah_width + 2, 55, "Ah");

        display.setFont(u8g2_font_profont12_tr);
        display.sendBuffer();
    }
};

#endif // ENERGY_VIEW_H
