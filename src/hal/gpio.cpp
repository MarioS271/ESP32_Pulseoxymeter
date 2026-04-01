/**
 * @file gpio.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "include/hal/gpio.h"

#include <algorithm>
#include <soc/gpio_struct.h>
#include "types/smart_mutex.h"
#include "helpers/halt_execution.h"
#include "lib/logger/logger.h"
#include "lib/error/error.h"

namespace HAL::GPIO {
    Controller::Controller() :
        mutex(xSemaphoreCreateMutex())
    {
        if (mutex == nullptr) {
            LOGE("Failed to create mutex");
            halt_execution();
        }

        LOGD("Constructor called");
    }

    Controller::~Controller() {
        LOGD("Destructor called");

        shutdown();

        if (mutex != nullptr) {
            vSemaphoreDelete(mutex);
            mutex = nullptr;
        }
    }

    void Controller::enable_interrupts() const {
        ERROR_CHECK(gpio_install_isr_service(0));
        LOGI("Enabled GPIO per-pin interrupts");
    }

    void Controller::shutdown() {
        smart_mutex lock(mutex);

        for (const auto& entry : registered_entries) {
            gpio_reset_pin(entry.gpio_pin);
        }

        registered_entries.clear();

        LOGI("Shut down HAL::GPIO::Controller");
    }

    void Controller::add(const pin_config_t& entry) {
        smart_mutex lock(mutex);

        const auto pin_as_int = static_cast<uint8_t>(entry.gpio_pin);

        if (pin_as_int >= GPIO_NUM_MAX) {
            LOGE("Unable to register GPIO pin, invalid pin (out of range)");
            halt_execution();
        }

        gpio_pullup_t pullup_mode = GPIO_PULLUP_DISABLE;
        gpio_pulldown_t pulldown_mode = GPIO_PULLDOWN_DISABLE;

        switch (entry.pull_mode) {
            case GPIO_PULLUP_ONLY:
                pullup_mode = GPIO_PULLUP_ENABLE;
                break;

            case GPIO_PULLDOWN_ONLY:
                pulldown_mode = GPIO_PULLDOWN_ENABLE;
                break;

            case GPIO_PULLUP_PULLDOWN:
                pullup_mode = GPIO_PULLUP_ENABLE;
                pulldown_mode = GPIO_PULLDOWN_ENABLE;
                break;

            default: break;
        }

        if (GPIO_IS_VALID_OUTPUT_GPIO(entry.gpio_pin)) {
            ERROR_CHECK(gpio_hold_dis(entry.gpio_pin));
        }

        const gpio_config_t config = {
            .pin_bit_mask = (1ULL << pin_as_int),
            .mode = entry.mode,
            .pull_up_en = pullup_mode,
            .pull_down_en = pulldown_mode,
            .intr_type = entry.intr_type
        };
        ERROR_CHECK(gpio_config(&config));

        registered_entries.push_back(
            saved_config_entry_t{
                entry.gpio_pin,
                entry.mode
            }
        );

        LOGD("Initialized pin %d", pin_as_int);
    }

    void Controller::set_level(const gpio_num_t gpio_pin, const level_t level) const {
        smart_mutex lock(mutex);

        const auto entry = std::ranges::find_if(
            registered_entries,
            [gpio_pin](const gpio_num_t pin) {
                return pin == gpio_pin;
            },
            &saved_config_entry_t::gpio_pin
        );

        if (entry == registered_entries.end() || !(entry->mode & GPIO_MODE_DEF_OUTPUT)) {
            LOGE("Unable to set GPIO pin level, invalid pin (either not an output pin or not registered)");
            halt_execution();
        }

        WARN_CHECK(gpio_set_level(gpio_pin, static_cast<uint32_t>(level)));

        LOGV("Set pin %hhu to %s", gpio_pin, level == level_t::HIGH ? "HIGH" : "LOW");
    }

    level_t Controller::get_level(const gpio_num_t gpio_pin) const {
        smart_mutex lock(mutex);

        const auto entry = std::ranges::find_if(
            registered_entries,
            [gpio_pin](const gpio_num_t pin) {
                return pin == gpio_pin;
            },
            &saved_config_entry_t::gpio_pin
        );

        if (entry == registered_entries.end() || !(entry->mode & GPIO_MODE_DEF_INPUT)) {
            LOGE("Unable to get GPIO pin level, invalid pin (either not an input pin or not registered)");
            halt_execution();
        }

        const auto level = static_cast<level_t>(gpio_get_level(gpio_pin));

        LOGV("Read state %s from pin %hhu", level == level_t::HIGH ? "HIGH" : "LOW",  gpio_pin);
        return level;
    }

    fast_gpio_path_t Controller::get_fast_path_data(gpio_num_t gpio_pin) const {
        smart_mutex lock(mutex);

        const auto entry = std::ranges::find_if(
            registered_entries,
            [gpio_pin](const gpio_num_t pin) {
                return pin == gpio_pin;
            },
            &saved_config_entry_t::gpio_pin
        );

        if (entry == registered_entries.end() || !(entry->mode & GPIO_MODE_DEF_OUTPUT)) {
            LOGE("Unable to get gpio fast path, invalid pin (either not an output pin or not registered)");
            halt_execution();
        }

        fast_gpio_path_t path{};

        path.set_register = &::GPIO.out_w1ts.val;
        path.clear_register = &::GPIO.out_w1tc.val;
        path.pin_mask = (1U << static_cast<uint32_t>(gpio_pin));

        LOGV("Constructed gpio fast path struct for pin %hhu (bitmask 0x%08lx)", gpio_pin, path.pin_mask);
        return path;
    }
}
