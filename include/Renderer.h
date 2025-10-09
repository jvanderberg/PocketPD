#ifndef RENDERER_H
#define RENDERER_H

#include "AppState.h"

/**
 * @brief Boot screen renderer
 *
 * Pure function: (state, display) → void
 * Templated to accept any display type (U8G2 or MockU8G2)
 */
class BootRenderer {
public:
    template<typename Display>
    void render(const AppState& state, Display& display);
};

/**
 * @brief Capability display renderer
 */
class CapabilityRenderer {
public:
    template<typename Display>
    void render(const AppState& state, Display& display);
};

/**
 * @brief Normal operating mode renderer (PPS/PDO/QC)
 */
class NormalRenderer {
public:
    template<typename Display>
    void render(const AppState& state, Display& display);
};

/**
 * @brief Energy tracking renderer
 */
class EnergyRenderer {
public:
    template<typename Display>
    void render(const AppState& state, Display& display);
};

/**
 * @brief Chart renderer - displays voltage/current over time
 */
class ChartRenderer {
public:
    template<typename Display>
    void render(const AppState& state, Display& display);
};

/**
 * @brief Menu renderer
 */
class MenuRenderer {
public:
    template<typename Display>
    void render(const AppState& state, Display& display);
};

// Template implementations (must be in header for templates)
#include "RendererImpl.h"

#endif // RENDERER_H
