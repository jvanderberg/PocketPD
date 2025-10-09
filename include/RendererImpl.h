#ifndef RENDERER_IMPL_H
#define RENDERER_IMPL_H

// Template implementations for renderers
// This file is included by Renderer.h

#ifdef UNIT_TEST
// For tests, provide mocks
#include <stdio.h>  // For sprintf
extern const uint8_t image_PocketPD_Logo[];
extern const uint8_t* arrow_bitmapallArray[];
extern const uint8_t u8g2_font_profont12_tr[];
extern const uint8_t u8g2_font_6x13_tr[];
extern const uint8_t u8g2_font_profont11_tr[];
extern const uint8_t u8g2_font_profont22_tr[];
extern const uint8_t u8g2_font_profont15_tr[];
extern const uint8_t u8g2_font_profont17_tr[];
extern const uint8_t u8g2_font_micro_tr[];
#else
#include <U8g2lib.h>
#include <image.h>
#endif

// Cursor positions for blinking underline
static constexpr int voltage_cursor_position[] = {40, 33, 26};
static constexpr int current_cursor_position[] = {41, 34, 27};

/**
 * @brief Boot screen renderer
 */
template<typename Display>
void BootRenderer::render(const AppState& state, Display& display) {
    display.clearBuffer();
    display.drawBitmap(0, 0, 128 / 8, 64, image_PocketPD_Logo);
    display.setFont(u8g2_font_profont12_tr);
    display.drawStr(67, 64, "FW: ");
    display.drawStr(87, 64, VERSION);
    display.sendBuffer();
}

/**
 * @brief Capability display renderer
 *
 * Displays available power profiles from menu items
 */
template<typename Display>
void CapabilityRenderer::render(const AppState& state, Display& display) {
    display.clearBuffer();

    if (state.numMenuItems == 0) {
        display.setFontMode(1);
        display.setFont(u8g2_font_6x13_tr);
        display.drawStr(8, 34, "No Profile Detected");
        display.sendBuffer();
        return;
    }

    display.setFontMode(1);
    display.setBitmapMode(1);
    display.setFont(u8g2_font_profont11_tr);

    // Print menu items as capabilities
    for (int i = 0; i < state.numMenuItems; i++) {
        int linelocation = 9 * (i + 1);
        const MenuItem& item = state.menuItems[i];

        display.setCursor(5, linelocation);
        if (item.isPPS) {
            display.print("PPS: ");
            display.print(item.voltage_mv / 1000.0, 1);
            display.print("V~");
            display.print(item.maxVoltage_mv / 1000.0, 1);
            display.print("V @ ");
            display.print(item.maxCurrent_ma / 1000.0, 0);
            display.print("A");
        } else {
            display.print("PDO: ");
            display.print(item.voltage_mv / 1000.0, 0);
            display.print("V @ ");
            display.print(item.maxCurrent_ma / 1000.0, 0);
            display.print("A");
        }
    }

    display.sendBuffer();
}

/**
 * @brief Normal operating mode renderer
 */
template<typename Display>
void NormalRenderer::render(const AppState& state, Display& display) {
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

/**
 * @brief Energy tracking renderer
 *
 * Note: Current session time display is simplified - shows historical time only.
 * For live updating, pass current timestamp to renderer or update state more frequently.
 */
template<typename Display>
void EnergyRenderer::render(const AppState& state, Display& display) {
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

/**
 * @brief Chart renderer - voltage and current over time
 */
template<typename Display>
void ChartRenderer::render(const AppState& state, Display& display) {
    display.clearBuffer();
    display.setDrawColor(1);
    display.setFontMode(1);

    // Chart dimensions
    const int chartHeight = 28;  // Height for each chart (V and A)
    const int vChartY = 2;       // Voltage chart starts at Y=2
    const int aChartY = 34;      // Current chart starts at Y=34
    const int chartWidth = 108;  // Width for chart data (leave 20px on right for chevron)

    // Draw chart boxes
    display.drawFrame(0, vChartY, chartWidth, chartHeight);  // Voltage chart box
    display.drawFrame(0, aChartY, chartWidth, chartHeight);  // Current chart box

    // Draw animated chevron on right side (only when output is enabled)
    if (state.outputEnabled) {
        display.setBitmapMode(1);
        display.drawXBMP(108, 22, 20, 20, arrow_bitmapallArray[state.counter_gif]);
    }

    // Draw current voltage/current values around the arrow (1 pixel to the right)
    char buffer[8];
    display.setFont(u8g2_font_micro_tr);
    sprintf(buffer, "%.1fV", state.vbus_voltage_mv / 1000.0f);
    display.drawStr(109, 10, buffer);  // Above arrow
    sprintf(buffer, "%.1fA", state.ina_current_ma / 1000.0f);
    display.drawStr(109, 54, buffer);  // Below arrow

    // If we have no data, we're done (chart boxes and center lines already drawn)
    if (state.chartSampleCount == 0) {
        display.sendBuffer();
        return;
    }

    // Find min/max for voltage and current to scale the charts
    float minV = state.chartVoltage[0];
    float maxV = state.chartVoltage[0];
    float minA = state.chartCurrent[0];
    float maxA = state.chartCurrent[0];

    for (int i = 0; i < state.chartSampleCount; i++) {
        if (state.chartVoltage[i] < minV) minV = state.chartVoltage[i];
        if (state.chartVoltage[i] > maxV) maxV = state.chartVoltage[i];
        if (state.chartCurrent[i] < minA) minA = state.chartCurrent[i];
        if (state.chartCurrent[i] > maxA) maxA = state.chartCurrent[i];
    }

    // Add 10% padding to ranges for better visualization
    float vRange = maxV - minV;
    float aRange = maxA - minA;
    if (vRange < 100) vRange = 100;  // Minimum 100mV range
    if (aRange < 100) aRange = 100;  // Minimum 100mA range
    minV -= vRange * 0.1f;
    maxV += vRange * 0.1f;
    minA -= aRange * 0.1f;
    maxA += aRange * 0.1f;

    // Draw voltage chart (left to right: oldest on left, newest on right)
    int startIdx = (state.chartSampleCount < chartWidth) ? 0 : state.chartWriteIndex;
    int numSamples = (state.chartSampleCount < chartWidth) ? state.chartSampleCount : chartWidth;

    for (int i = 0; i < numSamples - 1; i++) {
        int idx1 = (startIdx + i) % AppState::CHART_SAMPLES;
        int idx2 = (startIdx + i + 1) % AppState::CHART_SAMPLES;

        float v1 = state.chartVoltage[idx1];
        float v2 = state.chartVoltage[idx2];

        int y1 = vChartY + chartHeight - (int)((v1 - minV) / (maxV - minV) * chartHeight);
        int y2 = vChartY + chartHeight - (int)((v2 - minV) / (maxV - minV) * chartHeight);

        // Draw from left to right: oldest (i=0) on left, newest on right
        display.drawLine(i, y1, i + 1, y2);
    }

    // Draw current chart (left to right: oldest on left, newest on right)
    for (int i = 0; i < numSamples - 1; i++) {
        int idx1 = (startIdx + i) % AppState::CHART_SAMPLES;
        int idx2 = (startIdx + i + 1) % AppState::CHART_SAMPLES;

        float a1 = state.chartCurrent[idx1];
        float a2 = state.chartCurrent[idx2];

        int y1 = aChartY + chartHeight - (int)((a1 - minA) / (maxA - minA) * chartHeight);
        int y2 = aChartY + chartHeight - (int)((a2 - minA) / (maxA - minA) * chartHeight);

        // Draw from left to right: oldest (i=0) on left, newest on right
        display.drawLine(i, y1, i + 1, y2);
    }

    display.sendBuffer();
}

/**
 * @brief Menu renderer
 */
template<typename Display>
void MenuRenderer::render(const AppState& state, Display& display) {
    display.clearBuffer();
    display.setFontMode(1);
    display.setBitmapMode(1);
    display.setFont(u8g2_font_profont11_tr);

    // Render each menu item
    for (int i = 0; i < state.numMenuItems; i++) {
        int linelocation = 9 * (i + 1);
        const MenuItem& item = state.menuItems[i];

        if (item.isPPS) {
            display.setCursor(5, linelocation);
            display.print("PPS: ");
            display.print(item.voltage_mv / 1000.0, 1);
            display.print("V~");
            display.print(item.maxVoltage_mv / 1000.0, 1);
            display.print("V @ ");
            display.print(item.maxCurrent_ma / 1000.0, 0);
            display.print("A");
        } else {
            display.setCursor(5, linelocation);
            display.print("PDO: ");
            display.print(item.voltage_mv / 1000.0, 0);
            display.print("V @ ");
            display.print(item.maxCurrent_ma / 1000.0, 0);
            display.print("A");
        }

        // Draw selection cursor
        if (i == state.menuPosition) {
            display.setCursor(0, linelocation);
            display.print(">");
        }
    }

    display.sendBuffer();
}

#endif // RENDERER_IMPL_H
