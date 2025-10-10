#ifndef CHART_VIEW_H
#define CHART_VIEW_H

#include "../AppState.h"

#ifdef UNIT_TEST
#include <stdio.h>
extern const uint8_t* arrow_bitmapallArray[];
extern const uint8_t u8g2_font_micro_tr[];
#else
#include <U8g2lib.h>
#include <image.h>
#endif

/**
 * @brief Chart view - displays voltage and current over time
 *
 * Shows two line charts (voltage and current) with auto-scaling,
 * current values, and animated output indicator.
 */
class ChartView {
public:
    template<typename Display>
    void render(const AppState& state, Display& display) {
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
        if (vRange < 1000) vRange = 1000;  // Minimum 1000mV range
        if (aRange < 1000) aRange = 1000;  // Minimum 1000mA range
        minV -= vRange * 0.1f;
        maxV += vRange * 0.1f;
        minA -= aRange * 0.1f;
        maxA += aRange * 0.1f;

        // Draw voltage chart (left to right: oldest on left, newest on right)
        int startIdx;
        int numSamples;

        if (state.chartSampleCount < AppState::CHART_SAMPLES) {
            // Not enough data to fill chart width - show all we have from beginning
            startIdx = 0;
            numSamples = state.chartSampleCount;
        } else {
            // Buffer is full - oldest sample is at chartWriteIndex
            startIdx = state.chartWriteIndex;
            numSamples = AppState::CHART_SAMPLES;
        }
 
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

            display.drawLine(i, y1,i + 1, y2);
        
        }

        display.sendBuffer();
    }
};

#endif // CHART_VIEW_H
