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
        data_ready_semaphore = xSemaphoreCreateBinary();

        device_handle = i2c.add_device(HAL::I2C::device_config_t{
            .address = I2C_ADDRESS,
            .clock_speed = 400'000,
            .address_bit_length = I2C_ADDR_BIT_LEN_7,
        });

        // Soft reset
        write_register(REG_MODE_CONFIG, 0x40);
        vTaskDelay(pdMS_TO_TICKS(10));

        // SpO2 mode (RED + IR), 100sps, 411µs pulse width, 18-bit, 4096nA range
        write_register(REG_MODE_CONFIG, 0x03);
        write_register(REG_SPO2_CONFIG, 0b01000111);

        // LED amplitudes (~7mA)
        write_register(REG_LED1_PA, 0x24);
        write_register(REG_LED2_PA, 0x24);

        // FIFO: no averaging, rollover enabled
        write_register(REG_FIFO_CONFIG, 0x10);

        // Enable PPG_RDY interrupt (new sample ready, bit 6)
        write_register(REG_INT_ENABLE_1, 0x40);

        // Clear any pending interrupts
        read_register(REG_INT_STATUS_1);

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
        if (device_handle == nullptr)
            return;

        gpio_isr_handler_remove(INT_PIN);
        write_register(REG_MODE_CONFIG, 0x80);

        if (data_ready_semaphore) {
            vSemaphoreDelete(data_ready_semaphore);
            data_ready_semaphore = nullptr;
        }

        device_handle = nullptr;
        LOGI("Shut down Device::Pulseoxymeter");
    }

    bool Pulseoxymeter::wait_for_sample() {
        if (xSemaphoreTake(data_ready_semaphore, pdMS_TO_TICKS(500)) != pdTRUE)
            return false;

        if (!read_fifo_sample(current_sample_))
            return false;

        detect_beat(current_sample_);
        return true;
    }

    void Pulseoxymeter::detect_beat(const Sample& s) {
        // Hysteresis finger detection: high threshold to turn on, low to turn off
        if (!finger_present_ && s.ir >= FINGER_ON_THRESHOLD) {
            finger_present_ = true;
            ir_dc_  = s.ir;
            red_dc_ = s.red;
            LOGD("Finger detected (IR=%" PRIu32 ")", s.ir);
        } else if (finger_present_ && s.ir < FINGER_OFF_THRESHOLD) {
            finger_present_ = false;
            ir_dc_          = 0;
            red_dc_         = 0;
            beat_above_     = false;
            beat_detected_  = false;
            LOGD("Finger removed (IR=%" PRIu32 ")", s.ir);
            return;
        }

        if (!finger_present_) {
            beat_detected_ = false;
            return;
        }

        // IIR low-pass — tracks DC baseline only (~1.3 s time constant at 100 sps)
        ir_dc_  = (ir_dc_  * 127 + s.ir)  / 128;
        red_dc_ = (red_dc_ * 127 + s.red) / 128;

        // AC component of IR
        const int32_t ir_ac = static_cast<int32_t>(s.ir) - static_cast<int32_t>(ir_dc_);

        // LOGV("IR=%" PRIu32 " IR_DC=%" PRIu32 " IR_AC=%" PRId32, s.ir, ir_dc_, ir_ac);

        // Rising edge above threshold
        if (!beat_above_ && ir_ac > BEAT_THRESHOLD) {
            LOGD("Rising edge (IR_AC=%" PRId32 ")", ir_ac);
            beat_above_    = true;
            beat_detected_ = false;
            return;
        }

        // Falling edge back through zero — heartbeat completed
        if (beat_above_ && ir_ac < 0) {
            beat_above_ = false;
            const int64_t now = esp_timer_get_time();
            if (now - last_beat_us_ >= BEAT_DEBOUNCE_US) {
                last_beat_us_  = now;
                beat_detected_ = true;
                LOGI("Beat detected");
                return;
            }
            LOGD("Beat debounced (%" PRId64 " µs since last)", now - last_beat_us_);
        }

        beat_detected_ = false;
    }

    void IRAM_ATTR Pulseoxymeter::data_ready_isr(void* arg) {
        auto* self = static_cast<Pulseoxymeter*>(arg);
        BaseType_t higher_priority_task_woken = pdFALSE;
        xSemaphoreGiveFromISR(self->data_ready_semaphore, &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
    }

    bool Pulseoxymeter::read_fifo_sample(Sample& out) const {
        read_register(REG_INT_STATUS_1);  // clear interrupt

        const uint8_t wr_ptr      = read_register(REG_FIFO_WR_PTR);
        const uint8_t rd_ptr      = read_register(REG_FIFO_RD_PTR);
        const uint8_t num_samples = (wr_ptr - rd_ptr + 32) % 32;

        if (num_samples == 0) return false;

        // Bulk-read all pending samples; return the most recent one
        uint8_t buf[32 * 6];
        const uint8_t reg = REG_FIFO_DATA;
        i2c.write_read(device_handle, &reg, 1, buf, num_samples * 6);

        const size_t last = (num_samples - 1) * 6;
        out.red = (static_cast<uint32_t>(buf[last + 0] & 0x03) << 16)
                | (static_cast<uint32_t>(buf[last + 1]) << 8)
                |  static_cast<uint32_t>(buf[last + 2]);
        out.ir  = (static_cast<uint32_t>(buf[last + 3] & 0x03) << 16)
                | (static_cast<uint32_t>(buf[last + 4]) << 8)
                |  static_cast<uint32_t>(buf[last + 5]);

        return true;
    }

    void Pulseoxymeter::write_register(uint8_t reg, uint8_t value) const {
        const uint8_t buf[2] = {reg, value};
        i2c.write(device_handle, buf, 2);
    }

    uint8_t Pulseoxymeter::read_register(uint8_t reg) const {
        uint8_t value = 0;
        i2c.write_read(device_handle, &reg, 1, &value, 1);
        return value;
    }
}
