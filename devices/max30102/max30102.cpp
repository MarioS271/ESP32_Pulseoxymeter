/**
 * @file max30102.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "max30102.h"

#include <cinttypes>
#include <driver/gpio.h>
#include <esp_timer.h>
#include "lib/logger/logger.h"
#include "lib/error/error.h"

namespace Device {

    // ─────────────────────────────────────────────────────────────────────────
    // Construction / destruction
    // ─────────────────────────────────────────────────────────────────────────

    Max30102::Max30102() :
        i2c(HAL::I2C::Controller::get_instance()),
        gpio(HAL::GPIO::Controller::get_instance())
    {
        init_time_array();
        LOGD("Constructor called");
    }

    Max30102::~Max30102() {
        shutdown();
        LOGD("Destructor called");
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Hardware init / shutdown
    // ─────────────────────────────────────────────────────────────────────────

    void Max30102::initialize() {
        data_ready_semaphore = xSemaphoreCreateBinary();

        device_handle = i2c.add_device(HAL::I2C::device_config_t{
            .address            = I2C_ADDRESS,
            .clock_speed        = 400'000,
            .address_bit_length = I2C_ADDR_BIT_LEN_7,
        });

        // Soft reset
        write_register(REG_MODE_CONFIG, 0x40);
        vTaskDelay(pdMS_TO_TICKS(10));

        // SpO2 mode (RED + IR), 100 sps, 411 µs pulse width, 18-bit, 4096 nA range
        write_register(REG_MODE_CONFIG, 0x03);
        write_register(REG_SPO2_CONFIG, 0b01000111);

        // LED amplitudes (~25 mA)
        write_register(REG_LED1_PA, 0x7F);
        write_register(REG_LED2_PA, 0x7F);

        // FIFO: no averaging, rollover enabled
        write_register(REG_FIFO_CONFIG, 0x10);

        // Enable PPG_RDY interrupt (bit 6)
        write_register(REG_INT_ENABLE_1, 0x40);

        // Clear any pending interrupts
        read_register(REG_INT_STATUS_1);

        gpio.add(HAL::GPIO::pin_config_t{
            .gpio_pin  = INT_PIN,
            .mode      = GPIO_MODE_INPUT,
            .pull_mode = GPIO_PULLUP_ONLY,
            .intr_type = GPIO_INTR_NEGEDGE,
        });
        ERROR_CHECK(gpio_isr_handler_add(INT_PIN, data_ready_isr, this));

        LOGI("Initialized Device::Max30102");
    }

    void Max30102::shutdown() {
        if (device_handle == nullptr)
            return;

        gpio_isr_handler_remove(INT_PIN);
        write_register(REG_MODE_CONFIG, 0x80);

        if (data_ready_semaphore) {
            vSemaphoreDelete(data_ready_semaphore);
            data_ready_semaphore = nullptr;
        }

        device_handle = nullptr;
        LOGI("Shut down Device::Max30102");
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Main sample loop
    // ─────────────────────────────────────────────────────────────────────────

    bool Max30102::wait_for_sample() {
        if (xSemaphoreTake(data_ready_semaphore, pdMS_TO_TICKS(500)) != pdTRUE)
            return false;

        if (!read_fifo_sample(current_sample_))
            return false;

        detect_beat(current_sample_);

        if (finger_present_ && push_sample(current_sample_))
            run_analysis();

        return true;
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Finger + beat detection
    // ─────────────────────────────────────────────────────────────────────────

    void Max30102::detect_beat(const Sample& s) {
        if (!finger_present_ && s.ir >= FINGER_ON_THRESHOLD) {
            finger_present_        = true;
            ir_dc_                 = s.ir;
            red_dc_                = s.red;
            buffer_full_           = false;
            buffer_head_           = 0;
            beat_settling_counter_ = BEAT_SETTLING_SAMPLES;
            beat_above_            = false;
            { auto lk = latest_vitals_.lock(); lk->opt.reset(); }
            LOGD("Finger detected (IR=%" PRIu32 ")", s.ir);
        } else if (finger_present_ && s.ir < FINGER_OFF_THRESHOLD) {
            finger_present_ = false;
            ir_dc_          = 0;
            red_dc_         = 0;
            beat_above_     = false;
            beat_detected_  = false;
            buffer_full_    = false;
            buffer_head_    = 0;
            { auto lk = latest_vitals_.lock(); lk->opt.reset(); }
            LOGD("Finger removed (IR=%" PRIu32 ")", s.ir);
            return;
        }

        if (!finger_present_) {
            beat_detected_ = false;
            return;
        }

        // IIR low-pass — tracks DC baseline (~1.3 s time constant at 100 sps)
        ir_dc_  = (ir_dc_  * 127 + s.ir)  / 128;
        red_dc_ = (red_dc_ * 127 + s.red) / 128;

        // Suppress beat detection until the DC filter has converged after finger placement
        if (beat_settling_counter_ > 0) {
            --beat_settling_counter_;
            beat_detected_ = false;
            beat_above_    = false;
            return;
        }

        const int32_t ir_ac = static_cast<int32_t>(s.ir) - static_cast<int32_t>(ir_dc_);

        if (!beat_above_ && ir_ac > BEAT_THRESHOLD) {
            LOGD("Rising edge (IR_AC=%" PRId32 ")", ir_ac);
            beat_above_    = true;
            beat_detected_ = false;
            return;
        }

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

    // ─────────────────────────────────────────────────────────────────────────
    // Circular buffer
    // ─────────────────────────────────────────────────────────────────────────

    bool Max30102::push_sample(const Sample& s) {
        ir_buffer_[buffer_head_]  = static_cast<int32_t>(s.ir);
        red_buffer_[buffer_head_] = static_cast<int32_t>(s.red);

        buffer_head_ = (buffer_head_ + 1) % BUFFER_SIZE;

        if (!buffer_full_ && buffer_head_ == 0)
            buffer_full_ = true;

        return buffer_full_;
    }

    // ─────────────────────────────────────────────────────────────────────────
    // Algorithm pipeline
    // ─────────────────────────────────────────────────────────────────────────

    void Max30102::run_analysis() {
        int32_t ir_work[BUFFER_SIZE];
        int32_t red_work[BUFFER_SIZE];

        for (int i = 0; i < BUFFER_SIZE; i++) {
            const int src = (buffer_head_ + i) % BUFFER_SIZE;
            ir_work[i]    = ir_buffer_[src];
            red_work[i]   = red_buffer_[src];
        }

        uint64_t ir_mean  = 0;
        uint64_t red_mean = 0;
        remove_dc_part(ir_work, red_work, &ir_mean, &red_mean);

        remove_trend_line(ir_work);
        remove_trend_line(red_work);

        const int raw_hr = calculate_heart_rate(ir_work, &r0_scratch_, autocorr_scratch_);
        const Vitals result{
            .heart_rate_bpm = (raw_hr >= 30 && raw_hr <= 200) ? raw_hr : 0,
            .spo2_percent   = spo2_measurement(ir_work, red_work, ir_mean, red_mean),
            .correlation    = correlation_datay_datax(red_work, ir_work),
        };

        {
            auto lk = latest_vitals_.lock();
            lk->opt = result;
        }

        LOGI("HR=%d bpm  SpO2=%.1f%%  corr=%.3f",
             result.heart_rate_bpm,
             result.spo2_percent,
             result.correlation);
    }

    // ─────────────────────────────────────────────────────────────────────────
    // ISR + low-level I²C helpers
    // ─────────────────────────────────────────────────────────────────────────

    void IRAM_ATTR Max30102::data_ready_isr(void* arg) {
        auto* self = static_cast<Max30102*>(arg);
        BaseType_t higher_priority_task_woken = pdFALSE;
        xSemaphoreGiveFromISR(self->data_ready_semaphore, &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
    }

    bool Max30102::read_fifo_sample(Sample& out) const {
        read_register(REG_INT_STATUS_1);  // clear interrupt

        const uint8_t wr_ptr      = read_register(REG_FIFO_WR_PTR);
        const uint8_t rd_ptr      = read_register(REG_FIFO_RD_PTR);
        const uint8_t num_samples = (wr_ptr - rd_ptr + 32) % 32;

        if (num_samples == 0) return false;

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

    void Max30102::write_register(uint8_t reg, uint8_t value) const {
        const uint8_t buf[2] = {reg, value};
        i2c.write(device_handle, buf, 2);
    }

    uint8_t Max30102::read_register(uint8_t reg) const {
        uint8_t value = 0;
        i2c.write_read(device_handle, &reg, 1, &value, 1);
        return value;
    }

} // namespace Device
