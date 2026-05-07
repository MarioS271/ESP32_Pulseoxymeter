/**
 * @file pulseoxymeter.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "devices/max30102/max30102.h"
#include "devices/display/display.h"
#include "devices/led_and_buzzer/led_and_buzzer.h"
#include "types/protected_struct.h"

class Pulseoxymeter {
    explicit Pulseoxymeter();

public:
    static Pulseoxymeter& get_instance() {
        static Pulseoxymeter _instance;
        return _instance;
    }

    Pulseoxymeter(const Pulseoxymeter&)            = delete;
    Pulseoxymeter& operator=(const Pulseoxymeter&) = delete;

    Device::Max30102    max30102;
    Device::Display     display;
    Device::LedAndBuzzer led_and_buzzer;

    struct data_struct {
        uint8_t  spo2;
        uint8_t  heart_rate;
        float    correlation;
        bool     beat_detected;
        bool     finger_present;
        bool     alert_active;
        int32_t  waveform_sample;
    };
    protected_struct<data_struct> data{};

    struct task_config_t {
        TaskFunction_t  task_function;
        const char*     task_name;
        uint32_t        stack_size;
        void*           params_for_task;
        UBaseType_t     priority;
        TaskHandle_t*   created_task_handle;
        BaseType_t      core_id;
    };

    void create_task(const task_config_t& config);
};
