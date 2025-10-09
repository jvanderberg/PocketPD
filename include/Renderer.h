#ifndef RENDERER_H
#define RENDERER_H

#include "AppState.h"

/**
 * @brief Base renderer interface
 *
 * Pure function: state → pixels
 * Different implementations for different screens.
 */
class Renderer {
public:
    virtual ~Renderer() = default;

    /**
     * @brief Render state to display
     * @param state Current application state
     */
    virtual void render(const AppState& state) = 0;
};

/**
 * @brief Boot screen renderer
 */
class BootRenderer : public Renderer {
public:
    void render(const AppState& state) override;
};

/**
 * @brief Capability display renderer
 */
class CapabilityRenderer : public Renderer {
public:
    void render(const AppState& state) override;
};

/**
 * @brief Normal operating mode renderer (PPS/PDO/QC)
 */
class NormalRenderer : public Renderer {
public:
    void render(const AppState& state) override;
};

/**
 * @brief Energy tracking renderer
 */
class EnergyRenderer : public Renderer {
public:
    void render(const AppState& state) override;
};

/**
 * @brief Menu renderer
 */
class MenuRenderer : public Renderer {
public:
    void render(const AppState& state) override;
};

#endif // RENDERER_H
