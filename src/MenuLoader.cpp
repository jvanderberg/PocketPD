#include "MenuLoader.h"
#include "Logger.h"

MenuLoadResult loadMenuItems() {
    MenuLoadResult result = {};  // Zero-initialize

#ifdef TEST_MODE
    // Test mode: Create fake menu items for testing without USB-PD
    // Create 8 items total (7 PDOs + Help) to test menu scrolling

    // PDO: 5V @ 3A
    result.items[0].isPPS = false;
    result.items[0].isHelp = false;
    result.items[0].voltage_mv = 5000;
    result.items[0].maxVoltage_mv = 0;
    result.items[0].maxCurrent_ma = 3000;
    result.items[0].pdoIndex = 0;

    // PDO: 9V @ 3A
    result.items[1].isPPS = false;
    result.items[1].isHelp = false;
    result.items[1].voltage_mv = 9000;
    result.items[1].maxVoltage_mv = 0;
    result.items[1].maxCurrent_ma = 3000;
    result.items[1].pdoIndex = 1;

    // PDO: 12V @ 3A
    result.items[2].isPPS = false;
    result.items[2].isHelp = false;
    result.items[2].voltage_mv = 12000;
    result.items[2].maxVoltage_mv = 0;
    result.items[2].maxCurrent_ma = 3000;
    result.items[2].pdoIndex = 2;

    // PDO: 15V @ 3A
    result.items[3].isPPS = false;
    result.items[3].isHelp = false;
    result.items[3].voltage_mv = 15000;
    result.items[3].maxVoltage_mv = 0;
    result.items[3].maxCurrent_ma = 3000;
    result.items[3].pdoIndex = 3;

    // PDO: 20V @ 3A
    result.items[4].isPPS = false;
    result.items[4].isHelp = false;
    result.items[4].voltage_mv = 20000;
    result.items[4].maxVoltage_mv = 0;
    result.items[4].maxCurrent_ma = 3000;
    result.items[4].pdoIndex = 4;

    // PPS: 3.3V-11V @ 5A
    result.items[5].isPPS = true;
    result.items[5].isHelp = false;
    result.items[5].voltage_mv = 3300;
    result.items[5].maxVoltage_mv = 11000;
    result.items[5].maxCurrent_ma = 5000;
    result.items[5].pdoIndex = 5;

    // PPS: 3.3V-21V @ 5A
    result.items[6].isPPS = true;
    result.items[6].isHelp = false;
    result.items[6].voltage_mv = 3300;
    result.items[6].maxVoltage_mv = 21000;
    result.items[6].maxCurrent_ma = 5000;
    result.items[6].pdoIndex = 6;

    // Help menu item (last)
    result.items[7].isPPS = false;
    result.items[7].isHelp = true;
    result.items[7].voltage_mv = 0;
    result.items[7].maxVoltage_mv = 0;
    result.items[7].maxCurrent_ma = 0;
    result.items[7].pdoIndex = 0;

    result.itemCount = 8;
    result.qc3Available = false;

#else
    Hardware& hw = Hardware::get();

    Logger::println("loadMenuItems() called");
    Logger::print("  Number of PDOs from USB-PD chip: ");
    Logger::println(hw.usbpd.getNumPDO());

    int itemCount = 0;
    for (byte i = 0; i < hw.usbpd.getNumPDO() && itemCount < 7; i++) {
        result.items[itemCount].pdoIndex = i;
        result.items[itemCount].isHelp = false;

        if (i == hw.usbpd.getPPSIndex() && hw.usbpd.existPPS) {
            result.items[itemCount].isPPS = true;
            result.items[itemCount].voltage_mv = hw.usbpd.getPPSMinVoltage(i);
            result.items[itemCount].maxVoltage_mv = hw.usbpd.getPPSMaxVoltage(i);
            result.items[itemCount].maxCurrent_ma = hw.usbpd.getPPSMaxCurrent(i);
        } else {
            result.items[itemCount].isPPS = false;
            result.items[itemCount].voltage_mv = hw.usbpd.getPDOVoltage(i);
            result.items[itemCount].maxVoltage_mv = 0;
            result.items[itemCount].maxCurrent_ma = hw.usbpd.getPDOMaxcurrent(i);
        }
        itemCount++;
    }

    // Add Help menu item (last) - only if we have at least one PDO/PPS profile
    if (itemCount > 0) {
        result.items[itemCount].isPPS = false;
        result.items[itemCount].isHelp = true;
        result.items[itemCount].voltage_mv = 0;
        result.items[itemCount].maxVoltage_mv = 0;
        result.items[itemCount].maxCurrent_ma = 0;
        result.items[itemCount].pdoIndex = 0;
        itemCount++;
    }

    result.itemCount = itemCount;

    // TODO: Implement QC3.0 detection (currently not implemented in original code either)
    // QC3.0 would be detected via D+/D- voltage levels on the USB lines
    result.qc3Available = false;

#endif

    return result;
}
