/**
 * @file log_sources.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

#include <cstdint>

enum log_source : uint32_t {
    LOG_SOURCE_NONE = 0,
    LOG_SOURCE_HAL_GPIO = 1 << 0,
    LOG_SOURCE_HAL_LEDC = 1 << 1,
    LOG_SOURCE_HAL_ADC = 1 << 2,
    LOG_SOURCE_HAL_I2C = 1 << 3,
    LOG_SOURCE_DEVICE_PULSEOXYMETER = 1 << 4,
    LOG_SOURCE_DEVICE_DISPLAY = 1 << 5,
    LOG_SOURCE_DISPLAY_GRAPH = 1 << 6,
    LOG_SOURCE_DEVICE_LED_AND_BUZZER = 1 << 7,
    LOG_SOURCE_ALL = 0xffffffff
};