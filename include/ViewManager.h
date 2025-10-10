#ifndef VIEW_MANAGER_H
#define VIEW_MANAGER_H

#include "AppState.h"
#include "views/BootView.h"
#include "views/CapabilityView.h"
#include "views/NormalView.h"
#include "views/EnergyView.h"
#include "views/ChartView.h"
#include "views/MenuView.h"
#include "views/HelpView.h"

/**
 * @brief Manages all views and dispatches rendering based on state
 *
 * Single source of truth for view selection logic. Templated to work with
 * both U8G2 (production) and MockU8G2 (tests).
 *
 * Views are pure functions: (state, display) → void
 * They read from state and write to display, with no side effects.
 *
 * Usage in production:
 *   ViewManager<U8G2> viewManager;
 *   viewManager.render(state, hw.u8g2);
 *
 * Usage in tests:
 *   ViewManager<MockU8G2> viewManager;
 *   viewManager.render(state, mockDisplay);
 */
template<typename Display>
class ViewManager {
private:
    BootView bootView;
    CapabilityView capabilityView;
    NormalView normalView;
    EnergyView energyView;
    ChartView chartView;
    MenuView menuView;
    HelpView helpView;

public:
    /**
     * @brief Render the current state to the display
     *
     * Selects appropriate view based on state.currentState
     * and state.output_display_mode.
     */
    void render(const AppState& state, Display& display) {
        switch (state.currentState) {
            case State::BOOT:
                bootView.render(state, display);
                break;

            case State::CAPDISPLAY:
                capabilityView.render(state, display);
                break;

            case State::NORMAL_PPS:
            case State::NORMAL_PDO:
            case State::NORMAL_QC:
                if (state.output_display_mode == OUTPUT_ENERGY) {
                    energyView.render(state, display);
                } else if (state.output_display_mode == OUTPUT_CHART) {
                    chartView.render(state, display);
                } else {
                    normalView.render(state, display);
                }
                break;

            case State::MENU:
                menuView.render(state, display);
                break;

            case State::HELP:
                helpView.render(state, display);
                break;

            default:
                // Unknown state - do nothing
                break;
        }
    }
};

#endif // VIEW_MANAGER_H
