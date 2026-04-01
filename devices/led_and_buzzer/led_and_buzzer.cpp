/**
 * @file led_and_buzzer.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "led_and_buzzer.h"

#include "lib/logger/logger.h"
#include "lib/error/error.h"

namespace Device {
    LedAndBuzzer::LedAndBuzzer() :
        gpio(HAL::GPIO::Controller::get_instance())
    {
        LOGD("Constructor called");
    }

    LedAndBuzzer::~LedAndBuzzer() {
        if (timer_handle) {
            esp_timer_stop(timer_handle);
            esp_timer_delete(timer_handle);
        }
        LOGD("Destructor called");
    }

    void LedAndBuzzer::initialize() {
        gpio.add(
            HAL::GPIO::pin_config_t{
                .gpio_pin = OUTPUT_PIN,
                .mode = GPIO_MODE_OUTPUT,
                .pull_mode = GPIO_FLOATING,
                .intr_type = GPIO_INTR_DISABLE,
            }
        );

        const esp_timer_create_args_t timer_args = {
            .callback = &timer_callback,
            .arg = this,
            .name = "led_buzzer_off",
        };
        ERROR_CHECK(esp_timer_create(&timer_args, &timer_handle));

        LOGI("Initialized Device::LedAndBuzzer");
    }

    void LedAndBuzzer::pulse() const {
        gpio.set_level(OUTPUT_PIN, HAL::GPIO::level_t::HIGH);
        esp_timer_stop(timer_handle);
        ERROR_CHECK(esp_timer_start_once(timer_handle, PULSE_TIME_US));
        LOGV("Pulse started");
    }

    void LedAndBuzzer::timer_callback(void* arg) {
        const auto* self = static_cast<LedAndBuzzer*>(arg);
        self->gpio.set_level(OUTPUT_PIN, HAL::GPIO::level_t::LOW);
    }
}