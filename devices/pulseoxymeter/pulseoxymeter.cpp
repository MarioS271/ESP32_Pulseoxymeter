/**
 * @file pulseoxymeter.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "pulseoxymeter.h"

#include <cinttypes>
#include <driver/gpio.h>
#include <esp_timer.h>
#include "lib/logger/logger.h"
#include "lib/error/error.h"

namespace Device {
    Pulseoxymeter::Pulseoxymeter() :
        i2c(HAL::I2C::Controller::get_instance()),
        gpio(HAL::GPIO::Controller::get_instance())
    {
        LOGD("Constructor called");
    }

    Pulseoxymeter::~Pulseoxymeter() {
        shutdown();
        LOGD("Destructor called");
    }

    void Pulseoxymeter::initialize() {
        data_ready_sem = xSemaphoreCreateBinary();

        // Add MAX30102 to I2C bus
        dev_handle = i2c.add_device(HAL::I2C::device_config_t{
            .address = I2C_ADDRESS,
            .clock_speed = 400'000,
            .address_bit_length = I2C_ADDR_BIT_LEN_7,
        });

        // Reset sensor
        write_register(REG_MODE_CONFIG, 0x40);
        vTaskDelay(pdMS_TO_TICKS(10));

        // SpO2 mode (RED + IR), 100 samples/s, 18-bit ADC, 411us pulse width
        write_register(REG_MODE_CONFIG, 0x03);
        write_register(REG_SPO2_CONFIG, 0b01000111);  // 100sps, 411us, 4096nA range

        // LED pulse amplitudes (~7mA)
        write_register(REG_LED1_PA, 0x24);
        write_register(REG_LED2_PA, 0x24);

        // FIFO: no averaging, FIFO rollover enabled, almost-full at 17 empty slots (= 15 unread)
        write_register(REG_FIFO_CONFIG, 0b00010000 | 0x0F);

        // Enable FIFO-almost-full interrupt (bit 7 of INT_ENABLE_1)
        write_register(REG_INT_ENABLE_1, 0x80);

        // Clear any pending interrupt by reading status
        read_register(REG_INT_STATUS_1);

        // Configure INT pin: input, pull-up, falling edge (active-low open-drain)
        gpio.add(HAL::GPIO::pin_config_t{
            .gpio_pin = INT_PIN,
            .mode = GPIO_MODE_INPUT,
            .pull_mode = GPIO_PULLUP_ONLY,
            .intr_type = GPIO_INTR_NEGEDGE,
        });
        ERROR_CHECK(gpio_isr_handler_add(INT_PIN, data_ready_isr, this));

        LOGI("Initialized Device::Pulseoxymeter");
    }

    void Pulseoxymeter::shutdown() {
        if (dev_handle == nullptr) return;

        gpio_isr_handler_remove(INT_PIN);

        // Power-down the sensor
        write_register(REG_MODE_CONFIG, 0x80);

        if (data_ready_sem) {
            vSemaphoreDelete(data_ready_sem);
            data_ready_sem = nullptr;
        }

        dev_handle = nullptr;
        LOGI("Shutdown Device::Pulseoxymeter");
    }

    bool Pulseoxymeter::wait_and_process() {
        if (xSemaphoreTake(data_ready_sem, pdMS_TO_TICKS(500)) == pdTRUE) {
            return drain_fifo();
        }
        return false;
    }

    void IRAM_ATTR Pulseoxymeter::data_ready_isr(void* arg) {
        auto* self = static_cast<Pulseoxymeter*>(arg);
        BaseType_t higher_priority_task_woken = pdFALSE;
        xSemaphoreGiveFromISR(self->data_ready_sem, &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
    }

    bool Pulseoxymeter::drain_fifo() {
        // Clear interrupt status
        read_register(REG_INT_STATUS_1);

        const uint8_t wr_ptr = read_register(REG_FIFO_WR_PTR);
        const uint8_t rd_ptr = read_register(REG_FIFO_RD_PTR);
        const uint8_t num_samples = (wr_ptr - rd_ptr + 32) % 32;

        if (num_samples == 0) return false;

        // Each sample = 3 bytes RED + 3 bytes IR = 6 bytes
        constexpr size_t BYTES_PER_SAMPLE = 6;
        uint8_t buf[32 * BYTES_PER_SAMPLE];
        const size_t read_len = num_samples * BYTES_PER_SAMPLE;

        const uint8_t reg = REG_FIFO_DATA;
        i2c.write_read(dev_handle, &reg, 1, buf, read_len);

        bool beat_detected = false;

        for (uint8_t i = 0; i < num_samples; i++) {
            const size_t offset = i * BYTES_PER_SAMPLE;
            const uint32_t red = ((uint32_t)(buf[offset + 0] & 0x03) << 16)
                               | ((uint32_t)buf[offset + 1] << 8)
                               |  (uint32_t)buf[offset + 2];
            const uint32_t ir  = ((uint32_t)(buf[offset + 3] & 0x03) << 16)
                               | ((uint32_t)buf[offset + 4] << 8)
                               |  (uint32_t)buf[offset + 5];
            LOGV("RED=%" PRIu32 " IR=%" PRIu32, red, ir);

            // IIR low-pass filter to track DC baseline (alpha = 1/16)
            if (ir_mean == 0) ir_mean = ir;
            ir_mean = (ir_mean * 15 + ir) / 16;

            // Detect rising edge above threshold
            if (!beat_above && ir > ir_mean + BEAT_THRESHOLD) {
                beat_above = true;
            }
            // Detect falling edge back below mean → heartbeat
            else if (beat_above && ir < ir_mean) {
                beat_above = false;
                const int64_t now = esp_timer_get_time();
                if (now - last_beat_us >= BEAT_DEBOUNCE_US) {
                    last_beat_us = now;
                    beat_detected = true;
                    LOGI("Beat detected");
                }
            }
        }

        return beat_detected;
    }

    void Pulseoxymeter::write_register(uint8_t reg, uint8_t value) const {
        const uint8_t buf[2] = {reg, value};
        i2c.write(dev_handle, buf, 2);
    }

    uint8_t Pulseoxymeter::read_register(uint8_t reg) const {
        uint8_t value = 0;
        i2c.write_read(dev_handle, &reg, 1, &value, 1);
        return value;
    }
}
