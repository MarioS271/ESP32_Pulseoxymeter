/**
 * @file pulseoxymeter.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "include/pulseoxymeter.h"

Pulseoxymeter::Pulseoxymeter() {
    max30102.initialize();
    display.initialize();
    led_and_buzzer.initialize();
}

void Pulseoxymeter::create_task(const task_config_t& config) {
    xTaskCreatePinnedToCore(
        config.task_function,
        config.task_name,
        config.stack_size,
        config.params_for_task,
        config.priority,
        config.created_task_handle,
        config.core_id
    );
}
