#ifndef HELP_VIEW_H
#define HELP_VIEW_H

#include "../AppState.h"

#ifdef UNIT_TEST
#include <stdio.h>
extern const uint8_t u8g2_font_profont11_tr[];
#else
#include <U8g2lib.h>
#endif

/**
 * @brief Scrollable help text view
 *
 * Displays help text with ~21 chars per line, 7 lines visible.
 * Encoder scrolls through text, any button returns to menu.
 */
class HelpView {
public:
    template<typename Display>
    void render(const AppState& state, Display& display) {
        display.clearBuffer();
        display.setFontMode(1);
        display.setFont(u8g2_font_profont11_tr);

        // Help text array - 21 chars per line max
        static const char* helpText[] = {
            "=== PocketPD Help ===",
            "",
            "Spin: Spin the knob",
            "Click: Press the knob",
            "V/I: Button on left",
            "Output: Button on right",  
            "",
            "MENU:",
            "Spin to select",
            "Click to choose",
            "",
            "DISPLAY MODES:",
            "Main: V, I, Edit",
            "Energy: Wh, Ah, Time",
            "Chart: V/I graph",
            "Spin to change mode",
            "",
            "PPS ADJUSTMENT:",
            "Press V/I to edit",
            "voltage or current",
            "",
            "Spin to adjust value",
            "Click for fine/coarse",
            "",
            "OUTPUT ENABLE:",
            "Press Output button",
            "to turn power on/off",
            "",
            "Hold V/I to return",
            "to menu.",
            "",
            "Press any button",
            "to return to menu"
        };
        const int numLines = sizeof(helpText) / sizeof(helpText[0]);
        const int linesPerScreen = 7;

        // Use helpScrollIndex from state
        int scrollPos = state.helpScrollIndex;
        // Clamp to valid range
        if (scrollPos < 0) scrollPos = 0;
        if (scrollPos > numLines - linesPerScreen) scrollPos = numLines - linesPerScreen;
        if (numLines <= linesPerScreen) scrollPos = 0;

        // Render visible lines
        for (int i = 0; i < linesPerScreen && (scrollPos + i) < numLines; i++) {
            int y = 9 * (i + 1);
            display.setCursor(0, y);
            display.print(helpText[scrollPos + i]);
        }

        display.sendBuffer();
    }
};

#endif // HELP_VIEW_H
