/**
 * @file main.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include <esp_random.h>
#include "include/constants.h"
#include "lib/logger/logger.h"
#include "helpers/delay.h"
#include "devices/pulseoxymeter/pulseoxymeter.h"
#include "devices/display/display.h"
#include "devices/led_and_buzzer/led_and_buzzer.h"

extern "C" [[noreturn]] void app_main() {
    constexpr const char* TAG = "Main";

    delay(1000);  // To enable serial debugger to connect

    LOGI("=== Pulseoxymeter v%s ===", Constants::VERSION);
    LOGI("Made by %s", Constants::AUTHORS);
    LOGI("Hello, World!");
    LOGI("============================");

    auto& gpio = HAL::GPIO::Controller::get_instance();
    auto& i2c = HAL::I2C::Controller::get_instance();

    gpio.enable_interrupts();
    i2c.configure(
        HAL::I2C::bus_config_t{
            .port = I2C_NUM_0,
            .sda_pin = GPIO_NUM_8,
            .scl_pin = GPIO_NUM_9
        }
    );
    i2c.scan_for_devices();

    Device::Pulseoxymeter pulseoxymeter;
    Device::Display display;
    Device::LedAndBuzzer led_and_buzzer;

    pulseoxymeter.initialize();
    display.initialize();
    led_and_buzzer.initialize();

    display.set_cursor_position(0, 0);
    display.write_text("Hello, World!");
    display.write_buffer_to_display();

    // Device::Display::Graph<uint8_t, 20> test_graph(32, 0, 32);

    while (true) {
        if (pulseoxymeter.wait_for_sample() && pulseoxymeter.beat_received()) {
            led_and_buzzer.pulse();
        }

        // test_graph.push(esp_random() % 32);
        // test_graph.render_to_display_buffer(display);
        //
        // display.write_buffer_to_display();
    }
}