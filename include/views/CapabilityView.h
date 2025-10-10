#ifndef CAPABILITY_VIEW_H
#define CAPABILITY_VIEW_H

#include "../AppState.h"
#include "MenuView.h"  // For renderMenuItems helper

/**
 * @brief Capability display view
 *
 * Displays available power profiles without a selection cursor.
 * Used during the CAPDISPLAY state to show what the power supply offers.
 */
class CapabilityView {
public:
    template<typename Display>
    void render(const AppState& state, Display& display) {
        renderMenuItems(state, display, false);
    }
};

#endif // CAPABILITY_VIEW_H
