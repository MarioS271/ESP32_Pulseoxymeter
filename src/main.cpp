/**
 * @file main.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "include/constants.h"
#include "lib/logger/logger.h"
#include "helpers/delay.h"
// #include "devices/pulseoxymeter/pulseoxymeter.h"
#include "devices/display/display.h"
#include "devices/led_and_buzzer/led_and_buzzer.h"

extern "C" void app_main() {
    constexpr const char* TAG = "Main";

    LOGI("=== Pulseoxymeter v%s ===", Constants::VERSION);
    LOGI("Made by %s", Constants::AUTHORS);
    LOGI("Hello, World!");
    LOGI("============================");

    const auto& gpio = HAL::GPIO::Controller::get_instance();
    const auto& i2c = HAL::I2C::Controller::get_instance();

    gpio.enable_interrupts();
    i2c.scan_for_devices();

    // Device::Pulseoxymeter pulseoxymeter;
    Device::Display display;
    Device::LedAndBuzzer led_and_buzzer;

    display.set_cursor_position(0, 0);
    display.write_text("Hello, World!");

    while (true) {
        led_and_buzzer.pulse();
        delay(1000);
    }
}