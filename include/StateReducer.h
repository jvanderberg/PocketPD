#ifndef STATE_REDUCER_H
#define STATE_REDUCER_H

#include "AppState.h"
#include "Action.h"

/**
 * @brief Pure state reducer function
 *
 * Takes current state + action, returns new state.
 *
 * Rules:
 * 1. Pure function - no side effects
 * 2. No hardware access (no I2C, no GPIO, no timers)
 * 3. No I/O (no Serial, no OLED)
 * 4. Deterministic - same input always produces same output
 * 5. Never modifies input state (const reference)
 *
 * Side effects happen AFTER reducer returns, in main loop.
 */
AppState reduce(const AppState& state, const Action& action);

#endif // STATE_REDUCER_H
