/**
 * @file led_and_buzzer.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

#include <soc/gpio_num.h>
#include <esp_timer.h>
#include "include/log_sources.h"
#include "include/hal/gpio.h"

namespace Device {
    class LedAndBuzzer {
    private:
        static constexpr const char* TAG = "Device::LedAndBuzzer";
        static constexpr log_source LOG_SOURCE = LOG_SOURCE_DEVICE_LED_AND_BUZZER;

        static constexpr gpio_num_t OUTPUT_PIN = GPIO_NUM_3;
        static constexpr uint32_t PULSE_TIME_US = 100'000;

        HAL::GPIO::Controller& gpio;
        esp_timer_handle_t timer_handle = nullptr;

    private:
        /**
         * @brief 1
         *
         * @param arg A pointer to the class itsself
         */
        static void timer_callback(void* arg);

    public:
        explicit LedAndBuzzer();
        ~LedAndBuzzer();

        /**
         * @brief Sets up the necessary GPIO pin
         */
        void initialize();

        /**
         * @brief Sets the pin to high and registers a timer for PULSE_TIME_US microseconds later to disable the pin again
         */
        void pulse() const;
    };
}