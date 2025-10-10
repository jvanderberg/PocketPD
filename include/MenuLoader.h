#ifndef MENU_LOADER_H
#define MENU_LOADER_H

#include "AppState.h"
#include "Hardware.h"

/**
 * @brief Result of loading menu items
 */
struct MenuLoadResult {
    MenuItem items[8];
    int itemCount;
    bool qc3Available;
};

/**
 * @brief Load menu items from USB-PD hardware or test data
 *
 * In normal mode, queries the AP33772 chip for available PDOs/PPS profiles
 * and adds a Help menu item.
 *
 * In TEST_MODE, creates fake menu items for testing without USB-PD hardware.
 *
 * @return MenuLoadResult containing menu items, count, and QC3 availability
 */
MenuLoadResult loadMenuItems();

#endif // MENU_LOADER_H
