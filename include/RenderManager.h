#ifndef RENDER_MANAGER_H
#define RENDER_MANAGER_H

#include "AppState.h"
#include "Renderer.h"

/**
 * @brief Manages all renderers and dispatches rendering based on state
 *
 * Single source of truth for render logic. Templated to work with
 * both U8G2 (production) and MockU8G2 (tests).
 *
 * Usage in production:
 *   RenderManager<U8G2> renderManager;
 *   renderManager.render(state, hw.u8g2);
 *
 * Usage in tests:
 *   RenderManager<MockU8G2> renderManager;
 *   renderManager.render(state, mockDisplay);
 */
template<typename Display>
class RenderManager {
private:
    BootRenderer bootRenderer;
    CapabilityRenderer capRenderer;
    NormalRenderer normalRenderer;
    EnergyRenderer energyRenderer;
    ChartRenderer chartRenderer;
    MenuRenderer menuRenderer;

public:
    /**
     * @brief Render the current state to the display
     *
     * Selects appropriate renderer based on state.currentState
     * and state.output_display_mode.
     */
    void render(const AppState& state, Display& display) {
        switch (state.currentState) {
            case State::BOOT:
                bootRenderer.render(state, display);
                break;

            case State::CAPDISPLAY:
                capRenderer.render(state, display);
                break;

            case State::NORMAL_PPS:
            case State::NORMAL_PDO:
            case State::NORMAL_QC:
                if (state.output_display_mode == OUTPUT_ENERGY) {
                    energyRenderer.render(state, display);
                } else if (state.output_display_mode == OUTPUT_CHART) {
                    chartRenderer.render(state, display);
                } else {
                    normalRenderer.render(state, display);
                }
                break;

            case State::MENU:
                menuRenderer.render(state, display);
                break;

            default:
                // Unknown state - do nothing
                break;
        }
    }
};

#endif // RENDER_MANAGER_H
