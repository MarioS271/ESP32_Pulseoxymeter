/**
 * @file max30102.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <driver/i2c_master.h>
#include <esp_timer.h>
#include <optional>
#include "include/log_sources.h"
#include "include/hal/gpio.h"
#include "include/hal/i2c.h"
#include "types/protected_struct.h"

extern "C" {
    #include "max30102_algorithm.h"
}

namespace Device {
    class Max30102 {
    public:
        struct Sample {
            uint32_t red;  // 18-bit RED ADC value (0–262143)
            uint32_t ir;   // 18-bit IR  ADC value (0–262143)
        };

        struct Vitals {
            int    heart_rate_bpm;
            double spo2_percent;
            double correlation;
        };

    private:
        static constexpr const char* TAG        = "Device::Max30102";
        static constexpr log_source  LOG_SOURCE  = LOG_SOURCE_DEVICE_PULSEOXYMETER;

        static constexpr uint8_t    I2C_ADDRESS = 0x57;
        static constexpr gpio_num_t INT_PIN     = GPIO_NUM_7;

        #include "max30102_registers.inc.h"

        static constexpr uint32_t FINGER_ON_THRESHOLD  = 50'000;
        static constexpr uint32_t FINGER_OFF_THRESHOLD = 20'000;
        static constexpr int32_t  BEAT_THRESHOLD       = 300;
        static constexpr int64_t  BEAT_DEBOUNCE_US     = 300'000;

        HAL::I2C::Controller&  i2c;
        HAL::GPIO::Controller& gpio;

        i2c_master_dev_handle_t device_handle       = nullptr;
        SemaphoreHandle_t       data_ready_semaphore = nullptr;

        Sample   current_sample_ = {};
        uint32_t ir_dc_          = 0;
        uint32_t red_dc_         = 0;

        bool    finger_present_        = false;
        bool    beat_above_            = false;
        int64_t last_beat_us_          = 0;
        bool    beat_detected_         = false;
        // Counts down from BEAT_SETTLING_SAMPLES after each finger-on event.
        // Beat detection is suppressed while > 0, letting the IIR DC filter converge.
        static constexpr int BEAT_SETTLING_SAMPLES = 50;
        int beat_settling_counter_ = 0;

        int32_t ir_buffer_[BUFFER_SIZE]  = {};
        int32_t red_buffer_[BUFFER_SIZE] = {};
        int     buffer_head_             = 0;
        bool    buffer_full_             = false;

        double autocorr_scratch_[125] = {};
        double r0_scratch_            = 0.0;

        struct LatestVitals { std::optional<Vitals> opt; };
        protected_struct<LatestVitals> latest_vitals_{};

    private:
        static void IRAM_ATTR data_ready_isr(void* arg);

        void                  write_register(uint8_t reg, uint8_t value) const;
        [[nodiscard]] uint8_t read_register(uint8_t reg) const;
        [[nodiscard]] bool    read_fifo_sample(Sample& out) const;

        void detect_beat(const Sample& s);
        bool push_sample(const Sample& s);
        void run_analysis();

    public:
        explicit Max30102();
        ~Max30102();

        void initialize();
        void shutdown();

        [[nodiscard]] bool wait_for_sample();

        [[nodiscard]] bool beat_received() const { return beat_detected_; }
        [[nodiscard]] bool finger_present() const { return finger_present_; }

        [[nodiscard]] std::optional<Vitals> get_vitals() const {
            auto lk = latest_vitals_.lock();
            return lk->opt;
        }

        [[nodiscard]] Sample current_sample() const { return current_sample_; }
    };
}
