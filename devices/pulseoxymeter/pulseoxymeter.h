/**
 * @file pulseoxymeter.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <driver/i2c_master.h>
#include <esp_timer.h>
#include "include/log_sources.h"
#include "include/hal/gpio.h"
#include "include/hal/i2c.h"

namespace Device {
    class Pulseoxymeter {
    public:
        struct Sample {
            uint32_t red;  // 18-bit RED ADC value (0–262143)
            uint32_t ir;   // 18-bit IR  ADC value (0–262143)
        };

    private:
        static constexpr const char* TAG = "Device::Pulseoxymeter";
        static constexpr log_source LOG_SOURCE = LOG_SOURCE_DEVICE_PULSEOXYMETER;

        static constexpr uint8_t    I2C_ADDRESS = 0x57;
        static constexpr gpio_num_t INT_PIN     = GPIO_NUM_7;

        #include "pulseoxymeter_registers.inc.h"

        // IR crosses above this to declare finger present
        static constexpr uint32_t FINGER_ON_THRESHOLD  = 50'000;
        // IR must drop below this to declare finger removed (hysteresis)
        static constexpr uint32_t FINGER_OFF_THRESHOLD = 20'000;
        // IR AC amplitude required to register a rising edge
        static constexpr int32_t  BEAT_THRESHOLD       = 300;
        // Minimum µs between beats (~200 BPM max)
        static constexpr int64_t  BEAT_DEBOUNCE_US     = 300'000;

        HAL::I2C::Controller& i2c;
        HAL::GPIO::Controller& gpio;

        i2c_master_dev_handle_t device_handle       = nullptr;
        SemaphoreHandle_t       data_ready_semaphore = nullptr;

        // Last raw sample — available for SpO2 later
        Sample current_sample_ = {};

        // DC baselines tracked for both channels (red_dc_ needed for SpO2)
        uint32_t ir_dc_  = 0;
        uint32_t red_dc_ = 0;

        // Finger and beat detection state
        bool    finger_present_ = false;
        bool    beat_above_     = false;
        int64_t last_beat_us_   = 0;
        bool    beat_detected_  = false;

    private:
        static void IRAM_ATTR data_ready_isr(void* arg);

        void                  write_register(uint8_t reg, uint8_t value) const;
        [[nodiscard]] uint8_t read_register(uint8_t reg) const;
        [[nodiscard]] bool    read_fifo_sample(Sample& out) const;

        /** Runs beat detection on one sample, updates beat_detected_. */
        void detect_beat(const Sample& s);

    public:
        explicit Pulseoxymeter();
        ~Pulseoxymeter();

        void initialize();
        void shutdown();

        /**
         * @brief Blocks until a new sample is ready (PPG_RDY, ~10 ms at 100 sps),
         *        then reads it and runs beat detection internally.
         * @return true if a sample was read, false on timeout (500 ms).
         */
        [[nodiscard]] bool wait_for_sample();

        /**
         * @brief Returns whether the last wait_for_sample() completed a heartbeat.
         */
        [[nodiscard]] bool beat_received() const { return beat_detected_; }

        // Future:
        // [[nodiscard]] uint8_t get_spo2() const;
    };
}
