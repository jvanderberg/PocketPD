#ifndef BOOT_VIEW_H
#define BOOT_VIEW_H

#include "../AppState.h"

#ifdef UNIT_TEST
#include <stdio.h>
extern const uint8_t image_PocketPD_Logo[];
extern const uint8_t u8g2_font_profont12_tr[];
#else
#include <U8g2lib.h>
#include <image.h>
#endif

/**
 * @brief Boot screen view
 *
 * Displays the PocketPD logo and firmware version on startup.
 * Pure function: (state, display) → void
 */
class BootView {
public:
    template<typename Display>
    void render(const AppState& state, Display& display) {
        display.clearBuffer();
        display.drawBitmap(0, 0, 128 / 8, 64, image_PocketPD_Logo);
        display.setFont(u8g2_font_profont12_tr);
        display.drawStr(67, 64, "FW: ");
        display.drawStr(87, 64, VERSION);
        display.sendBuffer();
    }
};

#endif // BOOT_VIEW_H
