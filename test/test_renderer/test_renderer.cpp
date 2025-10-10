#include <unity.h>
#include "AppState.h"
#include "ViewManager.h"
#include "MockU8G2.h"

// Test helper to create a default state
static AppState createDefaultState() {
    AppState state;
    state.currentState = State::NORMAL_PPS;
    state.targetVoltage = 5000;
    state.targetCurrent = 1000;
    state.outputEnabled = false;
    state.supply_mode = MODE_CV;
    state.supply_adjust_mode = VOLTAGE_ADJUST;
    state.output_display_mode = OUTPUT_NORMAL;
    state.vbus_voltage_mv = 5000;
    state.ina_current_ma = 1000;
    state.version = 0;
    return state;
}

// ===== NormalView Tests =====

void test_normal_renderer_shows_voltage() {
    AppState state = createDefaultState();
    state.outputEnabled = true;
    state.vbus_voltage_mv = 12340;  // 12.34V

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("12.34"));
}

void test_normal_renderer_shows_current() {
    AppState state = createDefaultState();
    state.outputEnabled = true;
    state.ina_current_ma = 2500;  // 2.5A

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("2.50"));
}

void test_normal_renderer_shows_pps_protocol() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("PPS"));
}

void test_normal_renderer_shows_pdo_protocol() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PDO;

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("PDO"));
}

void test_normal_renderer_shows_cv_mode() {
    AppState state = createDefaultState();
    state.supply_mode = MODE_CV;

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("CV"));
}

void test_normal_renderer_shows_cc_mode() {
    AppState state = createDefaultState();
    state.supply_mode = MODE_CC;

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("CC"));
}

void test_normal_renderer_shows_target_voltage_in_pps() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.targetVoltage = 9000;  // 9000mV

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("9000"));
    TEST_ASSERT_TRUE(display.contains("mV"));
}

void test_normal_renderer_shows_target_current_in_pps() {
    AppState state = createDefaultState();
    state.currentState = State::NORMAL_PPS;
    state.targetCurrent = 3000;  // 3000mA

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("3000"));
    TEST_ASSERT_TRUE(display.contains("mA"));
}

void test_normal_renderer_shows_animation_when_output_enabled() {
    AppState state = createDefaultState();
    state.outputEnabled = true;

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("[XBMP]"));
}

void test_normal_renderer_shows_usbpd_voltage_when_output_disabled() {
    AppState state = createDefaultState();
    state.outputEnabled = false;
    state.vbus_voltage_mv = 0;           // INA226 reads 0 when output is off
    state.ina_current_ma = 0;
    state.usbpd_voltage_mv = 12000;      // USB-PD negotiated 12V

    MockU8G2 display;
    NormalView view;

    view.render(state, display);

    // Should show USB-PD voltage (12V), not INA voltage (0V)
    TEST_ASSERT_TRUE(display.contains("12.00"));
    // Should show 0 current
    TEST_ASSERT_TRUE(display.contains("0.00"));
}

// ===== EnergyView Tests =====

void test_energy_renderer_shows_voltage() {
    AppState state = createDefaultState();
    state.outputEnabled = true;
    state.vbus_voltage_mv = 5000;  // 5.00V

    MockU8G2 display;
    EnergyView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("5.00V"));
}

void test_energy_renderer_shows_current() {
    AppState state = createDefaultState();
    state.outputEnabled = true;
    state.ina_current_ma = 1500;  // 1.50A

    MockU8G2 display;
    EnergyView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("1.50A"));
}

void test_energy_renderer_shows_watt_hours() {
    AppState state = createDefaultState();
    state.accumulatedWh = 1.234;

    MockU8G2 display;
    EnergyView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("1.23"));
    TEST_ASSERT_TRUE(display.contains("Wh"));
}

void test_energy_renderer_shows_amp_hours() {
    AppState state = createDefaultState();
    state.accumulatedAh = 0.567;

    MockU8G2 display;
    EnergyView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("0.57"));
    TEST_ASSERT_TRUE(display.contains("Ah"));
}

void test_energy_renderer_shows_watts() {
    AppState state = createDefaultState();
    state.outputEnabled = true;
    state.vbus_voltage_mv = 5000;  // 5V
    state.ina_current_ma = 2000;   // 2A = 10W

    MockU8G2 display;
    EnergyView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("10"));
    TEST_ASSERT_TRUE(display.contains("W"));
}

void test_energy_renderer_shows_cv_mode() {
    AppState state = createDefaultState();
    state.supply_mode = MODE_CV;

    MockU8G2 display;
    EnergyView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("CV"));
}

void test_energy_renderer_shows_cc_mode() {
    AppState state = createDefaultState();
    state.supply_mode = MODE_CC;

    MockU8G2 display;
    EnergyView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("CC"));
}

// ===== MenuView Tests =====

void test_menu_renderer_shows_pps_item() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 1;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 3300;      // 3.3V min
    state.menuItems[0].maxVoltage_mv = 21000;  // 21V max
    state.menuItems[0].maxCurrent_ma = 5000;   // 5A

    MockU8G2 display;
    MenuView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("PPS"));
    TEST_ASSERT_TRUE(display.contains("3.3"));
    TEST_ASSERT_TRUE(display.contains("21.0"));
    TEST_ASSERT_TRUE(display.contains("5"));
}

void test_menu_renderer_shows_pdo_item() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 1;
    state.menuItems[0].isPPS = false;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 9000;     // 9V
    state.menuItems[0].maxCurrent_ma = 3000;  // 3A

    MockU8G2 display;
    MenuView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("PDO"));
    TEST_ASSERT_TRUE(display.contains("9"));
    TEST_ASSERT_TRUE(display.contains("3"));
}

void test_menu_renderer_shows_selection_cursor() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 2;
    state.menuPosition = 1;
    state.menuItems[0].isPPS = false;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 5000;
    state.menuItems[0].maxCurrent_ma = 3000;
    state.menuItems[1].isPPS = true;
    state.menuItems[1].isHelp = false;
    state.menuItems[1].voltage_mv = 3300;
    state.menuItems[1].maxVoltage_mv = 21000;
    state.menuItems[1].maxCurrent_ma = 5000;

    MockU8G2 display;
    MenuView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains(">"));
}

void test_menu_renderer_shows_multiple_items() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 3;
    state.menuItems[0].isPPS = false;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 5000;
    state.menuItems[0].maxCurrent_ma = 3000;
    state.menuItems[1].isPPS = false;
    state.menuItems[1].isHelp = false;
    state.menuItems[1].voltage_mv = 9000;
    state.menuItems[1].maxCurrent_ma = 3000;
    state.menuItems[2].isPPS = true;
    state.menuItems[2].isHelp = false;
    state.menuItems[2].voltage_mv = 3300;
    state.menuItems[2].maxVoltage_mv = 21000;
    state.menuItems[2].maxCurrent_ma = 5000;

    MockU8G2 display;
    MenuView view;

    view.render(state, display);

    // Should contain all three items
    TEST_ASSERT_TRUE(display.contains("5"));
    TEST_ASSERT_TRUE(display.contains("9"));
    TEST_ASSERT_TRUE(display.contains("21"));
}

// ===== CapabilityView Tests =====

void test_capability_renderer_shows_no_profile_when_empty() {
    AppState state = createDefaultState();
    state.currentState = State::CAPDISPLAY;
    state.numMenuItems = 0;

    MockU8G2 display;
    CapabilityView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("No Profile"));
}

void test_capability_renderer_shows_pps_capability() {
    AppState state = createDefaultState();
    state.currentState = State::CAPDISPLAY;
    state.numMenuItems = 1;
    state.menuItems[0].isPPS = true;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 3300;
    state.menuItems[0].maxVoltage_mv = 21000;
    state.menuItems[0].maxCurrent_ma = 5000;

    MockU8G2 display;
    CapabilityView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("PPS"));
    TEST_ASSERT_TRUE(display.contains("3.3"));
    TEST_ASSERT_TRUE(display.contains("21.0"));
}

void test_capability_renderer_shows_pdo_capability() {
    AppState state = createDefaultState();
    state.currentState = State::CAPDISPLAY;
    state.numMenuItems = 1;
    state.menuItems[0].isPPS = false;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 12000;
    state.menuItems[0].maxCurrent_ma = 2000;

    MockU8G2 display;
    CapabilityView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("PDO"));
    TEST_ASSERT_TRUE(display.contains("12"));
    TEST_ASSERT_TRUE(display.contains("2"));
}

void test_menu_renderer_shows_help_item() {
    AppState state = createDefaultState();
    state.currentState = State::MENU;
    state.numMenuItems = 2;
    state.menuItems[0].isPPS = false;
    state.menuItems[0].isHelp = false;
    state.menuItems[0].voltage_mv = 5000;
    state.menuItems[0].maxCurrent_ma = 3000;
    state.menuItems[1].isPPS = false;
    state.menuItems[1].isHelp = true;
    state.menuItems[1].voltage_mv = 0;
    state.menuItems[1].maxCurrent_ma = 0;

    MockU8G2 display;
    MenuView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("Help"));
}

// ===== BootView Tests =====

void test_boot_renderer_shows_version() {
    AppState state = createDefaultState();
    state.currentState = State::BOOT;

    MockU8G2 display;
    BootView view;

    view.render(state, display);

    TEST_ASSERT_TRUE(display.contains("FW:"));
    TEST_ASSERT_TRUE(display.contains("[BITMAP]"));
}

// ===== Test Runner =====

void setUp(void) {}
void tearDown(void) {}

#ifdef UNIT_TEST
int main(int argc, char **argv) {
    UNITY_BEGIN();
#else
void setup() {
    delay(2000);
    UNITY_BEGIN();
#endif

    // NormalRenderer tests
    RUN_TEST(test_normal_renderer_shows_voltage);
    RUN_TEST(test_normal_renderer_shows_current);
    RUN_TEST(test_normal_renderer_shows_pps_protocol);
    RUN_TEST(test_normal_renderer_shows_pdo_protocol);
    RUN_TEST(test_normal_renderer_shows_cv_mode);
    RUN_TEST(test_normal_renderer_shows_cc_mode);
    RUN_TEST(test_normal_renderer_shows_target_voltage_in_pps);
    RUN_TEST(test_normal_renderer_shows_target_current_in_pps);
    RUN_TEST(test_normal_renderer_shows_animation_when_output_enabled);
    RUN_TEST(test_normal_renderer_shows_usbpd_voltage_when_output_disabled);

    // EnergyRenderer tests
    RUN_TEST(test_energy_renderer_shows_voltage);
    RUN_TEST(test_energy_renderer_shows_current);
    RUN_TEST(test_energy_renderer_shows_watt_hours);
    RUN_TEST(test_energy_renderer_shows_amp_hours);
    RUN_TEST(test_energy_renderer_shows_watts);
    RUN_TEST(test_energy_renderer_shows_cv_mode);
    RUN_TEST(test_energy_renderer_shows_cc_mode);

    // MenuRenderer tests
    RUN_TEST(test_menu_renderer_shows_pps_item);
    RUN_TEST(test_menu_renderer_shows_pdo_item);
    RUN_TEST(test_menu_renderer_shows_selection_cursor);
    RUN_TEST(test_menu_renderer_shows_multiple_items);
    RUN_TEST(test_menu_renderer_shows_help_item);

    // CapabilityRenderer tests
    RUN_TEST(test_capability_renderer_shows_no_profile_when_empty);
    RUN_TEST(test_capability_renderer_shows_pps_capability);
    RUN_TEST(test_capability_renderer_shows_pdo_capability);

    // BootRenderer tests
    RUN_TEST(test_boot_renderer_shows_version);

#ifdef UNIT_TEST
    return UNITY_END();
}
#else
    UNITY_END();
}

void loop() {
    // Nothing to do here
}
#endif
