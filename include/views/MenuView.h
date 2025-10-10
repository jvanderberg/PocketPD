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

    // Menu scrolling: 7 lines visible at a time
    const int linesPerScreen = 7;
    int scrollOffset = 0;

    if (state.numMenuItems > linesPerScreen) {
        // Calculate scroll offset to keep selected item visible
        if (state.menuPosition < linesPerScreen) {
            scrollOffset = 0;
        } else if (state.menuPosition >= state.numMenuItems - linesPerScreen) {
            scrollOffset = state.numMenuItems - linesPerScreen;
        } else {
            scrollOffset = state.menuPosition - linesPerScreen + 1;
        }
    }

    // Render visible menu items
    for (int i = scrollOffset; i < state.numMenuItems && i < scrollOffset + linesPerScreen; i++) {
        int lineIndex = i - scrollOffset;
        int linelocation = 9 * (lineIndex + 1);
        const MenuItem& item = state.menuItems[i];

        display.setCursor(5, linelocation);
        if (item.isHelp) {
            display.print("Help");
        } else if (item.isPPS) {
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
