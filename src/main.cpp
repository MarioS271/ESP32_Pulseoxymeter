/**
 * @file main.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "include/constants.h"
#include "lib/logger/logger.h"
#include "helpers/delay.h"
#include "include/pulseoxymeter.h"
#include "tasks/tasks.h"

extern "C" [[noreturn]] void app_main() {
    constexpr const char* TAG = "Main";

    delay(1000);

    LOGI("=== Pulseoxymeter v%s ===", Constants::VERSION);
    LOGI("Made by %s", Constants::AUTHORS);
    LOGI("============================");

    auto& gpio = HAL::GPIO::Controller::get_instance();
    auto& i2c  = HAL::I2C::Controller::get_instance();
    gpio.enable_interrupts();
    i2c.configure(HAL::I2C::bus_config_t{
        .port    = I2C_NUM_0,
        .sda_pin = GPIO_NUM_8,
        .scl_pin = GPIO_NUM_9,
    });
    i2c.scan_for_devices();

    auto& ox = Pulseoxymeter::get_instance();

    ox.create_task({ sampling_task, "sampling", 4096, &ox, 5, nullptr, 0 });
    ox.create_task({ vitals_task,   "vitals",   4096, &ox, 3, nullptr, 0 });
    ox.create_task({ display_task,  "display",  4096, &ox, 1, nullptr, 0 });
    ox.create_task({ alert_task,    "alert",    2048, &ox, 4, nullptr, 0 });

    vTaskDelete(nullptr);
}
