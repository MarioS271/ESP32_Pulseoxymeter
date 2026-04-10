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
#include "include/log_sources.h"
#include "include/hal/gpio.h"
#include "include/hal/i2c.h"

namespace Device {
    class Pulseoxymeter {
    private:
        static constexpr const char* TAG = "Device::Pulseoxymeter";
        static constexpr log_source LOG_SOURCE = LOG_SOURCE_DEVICE_PULSEOXYMETER;

        static constexpr uint8_t I2C_ADDRESS = 0x57;
        static constexpr gpio_num_t INT_PIN = GPIO_NUM_7;

        // MAX30102 register addresses
        static constexpr uint8_t REG_INT_STATUS_1  = 0x00;
        static constexpr uint8_t REG_INT_ENABLE_1  = 0x02;
        static constexpr uint8_t REG_FIFO_WR_PTR   = 0x04;
        static constexpr uint8_t REG_OVF_COUNTER   = 0x05;
        static constexpr uint8_t REG_FIFO_RD_PTR   = 0x06;
        static constexpr uint8_t REG_FIFO_DATA      = 0x07;
        static constexpr uint8_t REG_FIFO_CONFIG    = 0x08;
        static constexpr uint8_t REG_MODE_CONFIG    = 0x09;
        static constexpr uint8_t REG_SPO2_CONFIG    = 0x0A;
        static constexpr uint8_t REG_LED1_PA        = 0x0C;
        static constexpr uint8_t REG_LED2_PA        = 0x0D;

        HAL::I2C::Controller& i2c;
        HAL::GPIO::Controller& gpio;

        // Beat detection: ADC counts above running mean to register a rising edge
        static constexpr uint32_t BEAT_THRESHOLD   = 500;
        // Minimum microseconds between beats (~200bpm max)
        static constexpr int64_t  BEAT_DEBOUNCE_US = 300'000;

        i2c_master_dev_handle_t dev_handle = nullptr;
        SemaphoreHandle_t data_ready_sem = nullptr;

        // Beat detection state
        uint32_t ir_mean       = 0;
        bool     beat_above    = false;
        int64_t  last_beat_us  = 0;

    private:
        static void IRAM_ATTR data_ready_isr(void* arg);

        void write_register(uint8_t reg, uint8_t value) const;
        [[nodiscard]] uint8_t read_register(uint8_t reg) const;

        /**
         * @brief Reads all available samples from the FIFO, runs beat detection.
         * @return true if at least one beat was detected in this batch
         */
        [[nodiscard]] bool drain_fifo();

    public:
        explicit Pulseoxymeter();
        ~Pulseoxymeter();

        /**
         * @brief Creates the I2C device and configures the sensor
         */
        void initialize();

        /**
         * @brief Shuts down the sensor and destroys the according I2C device
         */
        void shutdown();

        /**
         * @brief Blocks until the sensor signals data ready, then processes the FIFO.
         * @return true if a heartbeat was detected
         */
        [[nodiscard]] bool wait_and_process();
    };
}
