/**
 * @file tasks.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

namespace Task {
    [[noreturn]] void sensor_reader_task();
    [[noreturn]] void display_task();
}