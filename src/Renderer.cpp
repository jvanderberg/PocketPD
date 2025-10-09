#include "Renderer.h"
#include "Hardware.h"
#include <image.h>

// Cursor positions for blinking underline
static constexpr int voltage_cursor_position[] = {40, 33, 26};
static constexpr int current_cursor_position[] = {41, 34, 27};

/**
 * @brief Boot screen renderer
 */
void BootRenderer::render(const AppState& state) {
    Hardware& hw = Hardware::get();

    hw.u8g2.clearBuffer();
    hw.u8g2.drawBitmap(0, 0, 128 / 8, 64, image_PocketPD_Logo);
    hw.u8g2.setFont(u8g2_font_profont12_tr);
    hw.u8g2.drawStr(67, 64, "FW: ");
    hw.u8g2.drawStr(87, 64, VERSION);
    hw.u8g2.sendBuffer();
}

/**
 * @brief Capability display renderer
 */
void CapabilityRenderer::render(const AppState& state) {
    Hardware& hw = Hardware::get();

    hw.u8g2.clearBuffer();

    if (hw.usbpd.getNumPDO() == 0) {
        hw.u8g2.setFontMode(1);
        hw.u8g2.setFont(u8g2_font_6x13_tr);
        hw.u8g2.drawStr(8, 34, "No Profile Detected");
        hw.u8g2.sendBuffer();
        return;
    }

    hw.u8g2.setFontMode(1);
    hw.u8g2.setBitmapMode(1);
    hw.u8g2.setFont(u8g2_font_profont11_tr);

    // Print PDOs onto OLED
    for (byte i = 0; i < hw.usbpd.getNumPDO(); i++) {
        int linelocation = 9 * (i + 1);

        if (i != hw.usbpd.getPPSIndex()) {
            hw.u8g2.setCursor(5, linelocation);
            hw.u8g2.print("PDO: ");
            hw.u8g2.print(hw.usbpd.getPDOVoltage(i) / 1000.0, 0);
            hw.u8g2.print("V @ ");
            hw.u8g2.print(hw.usbpd.getPDOMaxcurrent(i) / 1000.0, 0);
            hw.u8g2.print("A");
        } else if (hw.usbpd.existPPS) {
            hw.u8g2.setCursor(5, linelocation);
            hw.u8g2.print("PPS: ");
            hw.u8g2.print(hw.usbpd.getPPSMinVoltage(i) / 1000.0, 1);
            hw.u8g2.print("V~");
            hw.u8g2.print(hw.usbpd.getPPSMaxVoltage(i) / 1000.0, 1);
            hw.u8g2.print("V @ ");
            hw.u8g2.print(hw.usbpd.getPPSMaxCurrent(i) / 1000.0, 0);
            hw.u8g2.print("A");
        }
    }

    hw.u8g2.sendBuffer();
}

/**
 * @brief Normal operating mode renderer
 */
void NormalRenderer::render(const AppState& state) {
    Hardware& hw = Hardware::get();
    char buffer[10];

    // Calculate display values
    float voltage, current;
    if (state.outputEnabled) {
        voltage = state.vbus_voltage_mv / 1000.0;
        current = state.ina_current_ma / 1000.0;
    } else {
        voltage = hw.usbpd.readVoltage() / 1000.0;
        current = 0;
    }

    hw.u8g2.clearBuffer();
    hw.u8g2.setFontMode(1);
    hw.u8g2.setBitmapMode(1);

    // Fixed labels
    hw.u8g2.setFont(u8g2_font_profont22_tr);
    hw.u8g2.drawStr(1, 14, "V");
    hw.u8g2.drawStr(1, 47, "A");

    // Protocol indicator
    hw.u8g2.setFont(u8g2_font_profont12_tr);
    switch (state.currentState) {
        case State::NORMAL_PPS:
            hw.u8g2.drawStr(110, 62, "PPS");
            break;
        case State::NORMAL_PDO:
            hw.u8g2.drawStr(110, 62, "PDO");
            break;
        case State::NORMAL_QC:
            hw.u8g2.drawStr(110, 62, "QC3.0");
            break;
        default:
            break;
    }

    // Display voltage/current readings
    hw.u8g2.setFont(u8g2_font_profont22_tr);
    sprintf(buffer, "%.2f", voltage);
    hw.u8g2.drawStr(75 - hw.u8g2.getStrWidth(buffer), 14, buffer);
    sprintf(buffer, "%.2f", current);
    hw.u8g2.drawStr(75 - hw.u8g2.getStrWidth(buffer), 47, buffer);

    // Display target voltage/current (if in PPS mode)
    if (state.currentState == State::NORMAL_PPS) {
        hw.u8g2.setFont(u8g2_font_profont15_tr);
        sprintf(buffer, "%d mV", state.targetVoltage);
        hw.u8g2.drawStr(75 - hw.u8g2.getStrWidth(buffer), 27, buffer);
        sprintf(buffer, "%d mA", state.targetCurrent);
        hw.u8g2.drawStr(75 - hw.u8g2.getStrWidth(buffer), 62, buffer);
    }

    // CV/CC indicator
    hw.u8g2.setFont(u8g2_font_profont12_tr);
    hw.u8g2.drawStr(110, 10, "CV");
    hw.u8g2.drawStr(110, 23, "CC");
    hw.u8g2.setDrawColor(2);
    if (state.supply_mode == MODE_CC) {
        hw.u8g2.drawBox(104, 13, 23, 12); // Highlight CC
    } else {
        hw.u8g2.drawBox(104, 0, 23, 12);  // Highlight CV
    }
    hw.u8g2.setDrawColor(1);

    // Blinking cursor (PPS and QC modes only)
    // TODO: Need timerFlag1 from somewhere for blinking
    // if (timerFlag1 && (state.currentState == State::NORMAL_PPS || state.currentState == State::NORMAL_QC)) {
    //     if (state.supply_adjust_mode == VOTLAGE_ADJUST) {
    //         hw.u8g2.drawLine(voltage_cursor_position[state.voltageIncrementIndex], 28,
    //                         voltage_cursor_position[state.voltageIncrementIndex] + 5, 28);
    //     } else {
    //         hw.u8g2.drawLine(current_cursor_position[state.currentIncrementIndex], 63,
    //                         current_cursor_position[state.currentIncrementIndex] + 5, 63);
    //     }
    // }

    // Animated output arrow
    if (state.outputEnabled) {
        hw.u8g2.drawXBMP(105, 28, 20, 20, arrow_bitmapallArray[state.counter_gif]);
    }

    hw.u8g2.sendBuffer();
}

/**
 * @brief Energy tracking renderer
 */
void EnergyRenderer::render(const AppState& state) {
    Hardware& hw = Hardware::get();
    char buffer[10];

    // Calculate display values
    float voltage, current;
    if (state.outputEnabled) {
        voltage = state.vbus_voltage_mv / 1000.0;
        current = state.ina_current_ma / 1000.0;
    } else {
        voltage = hw.usbpd.readVoltage() / 1000.0;
        current = 0;
    }

    hw.u8g2.clearBuffer();
    hw.u8g2.setDrawColor(1);
    hw.u8g2.setFontMode(1);
    hw.u8g2.setBitmapMode(1);

    // Top section - Compact real-time V/A
    hw.u8g2.setFont(u8g2_font_profont12_tr);
    sprintf(buffer, "%.2fV", voltage);
    hw.u8g2.drawStr(2, 10, buffer);
    sprintf(buffer, "%.2fA", current);
    hw.u8g2.drawStr(48, 10, buffer);

    // CV/CC indicator
    if (state.supply_mode == MODE_CC) {
        hw.u8g2.drawStr(94, 10, "CC");
    } else {
        hw.u8g2.drawStr(94, 10, "CV");
    }

    // Animated arrow (only when output is enabled)
    if (state.outputEnabled) {
        hw.u8g2.drawXBMP(108, 0, 20, 20, arrow_bitmapallArray[state.counter_gif]);
    }

    // Calculate total time: historical + current session
    unsigned long totalSeconds = state.historicalOutputTime;
    if (state.currentSessionStartTime > 0) {
        totalSeconds += (millis() - state.currentSessionStartTime) / 1000;
    }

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
    hw.u8g2.setFont(u8g2_font_profont17_tr);

    // Left column: Watts
    float watts = voltage * current;
    if (watts >= 100.0) {
        sprintf(buffer, "%.0f", watts);
    } else {
        sprintf(buffer, "%.1f", watts);
    }
    hw.u8g2.drawStr(2, 35, buffer);
    int watts_width = hw.u8g2.getStrWidth(buffer);
    hw.u8g2.drawStr(2 + watts_width + 2, 35, "W");

    // Time
    hw.u8g2.drawStr(2, 55, timeBuffer);

    // Right column: Wh
    double totalWh = state.accumulatedWh;
    if (totalWh < 10.0) {
        sprintf(buffer, "%.2f", totalWh);
    } else if (totalWh < 100.0) {
        sprintf(buffer, "%.1f", totalWh);
    } else {
        sprintf(buffer, "%.0f", totalWh);
    }
    hw.u8g2.drawStr(70, 35, buffer);
    int wh_width = hw.u8g2.getStrWidth(buffer);
    hw.u8g2.drawStr(70 + wh_width + 2, 35, "Wh");

    // Ah
    double totalAh = state.accumulatedAh;
    if (totalAh < 10.0) {
        sprintf(buffer, "%.2f", totalAh);
    } else if (totalAh < 100.0) {
        sprintf(buffer, "%.1f", totalAh);
    } else {
        sprintf(buffer, "%.0f", totalAh);
    }
    hw.u8g2.drawStr(70, 55, buffer);
    int ah_width = hw.u8g2.getStrWidth(buffer);
    hw.u8g2.drawStr(70 + ah_width + 2, 55, "Ah");

    hw.u8g2.setFont(u8g2_font_profont12_tr);
    hw.u8g2.sendBuffer();
}

/**
 * @brief Menu renderer
 */
void MenuRenderer::render(const AppState& state) {
    Hardware& hw = Hardware::get();

    hw.u8g2.clearBuffer();
    hw.u8g2.setFontMode(1);
    hw.u8g2.setBitmapMode(1);
    hw.u8g2.setFont(u8g2_font_profont11_tr);

    // Render each menu item
    for (int i = 0; i < state.numMenuItems; i++) {
        int linelocation = 9 * (i + 1);
        const MenuItem& item = state.menuItems[i];

        if (item.isPPS) {
            hw.u8g2.setCursor(5, linelocation);
            hw.u8g2.print("PPS: ");
            hw.u8g2.print(item.voltage_mv / 1000.0, 1);
            hw.u8g2.print("V~");
            hw.u8g2.print(item.maxVoltage_mv / 1000.0, 1);
            hw.u8g2.print("V @ ");
            hw.u8g2.print(item.maxCurrent_ma / 1000.0, 0);
            hw.u8g2.print("A");
        } else {
            hw.u8g2.setCursor(5, linelocation);
            hw.u8g2.print("PDO: ");
            hw.u8g2.print(item.voltage_mv / 1000.0, 0);
            hw.u8g2.print("V @ ");
            hw.u8g2.print(item.maxCurrent_ma / 1000.0, 0);
            hw.u8g2.print("A");
        }

        // Draw selection cursor
        if (i == state.menuPosition) {
            hw.u8g2.setCursor(0, linelocation);
            hw.u8g2.print(">");
        }
    }

    hw.u8g2.sendBuffer();
}
