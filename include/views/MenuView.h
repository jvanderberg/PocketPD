#ifndef MENU_VIEW_H
#define MENU_VIEW_H

#include "../AppState.h"

#ifdef UNIT_TEST
#include <stdio.h>
extern const uint8_t u8g2_font_6x13_tr[];
extern const uint8_t u8g2_font_profont11_tr[];
#else
#include <U8g2lib.h>
#endif

/**
 * @brief Helper function to render menu items (shared by CapabilityView and MenuView)
 */
template<typename Display>
void renderMenuItems(const AppState& state, Display& display, bool showCursor) {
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

    // Render each menu item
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

        // Draw selection cursor if requested
        if (showCursor && i == state.menuPosition) {
            display.setCursor(0, linelocation);
            display.print(">");
        }
    }

    display.sendBuffer();
}

/**
 * @brief Menu view with selection cursor
 *
 * Displays available power profiles with a cursor (">")
 * showing the currently selected item.
 */
class MenuView {
public:
    template<typename Display>
    void render(const AppState& state, Display& display) {
        renderMenuItems(state, display, true);
    }
};

#endif // MENU_VIEW_H
