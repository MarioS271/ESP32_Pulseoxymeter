/**
 * @file tasks.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

void sampling_task(void* pvParameters);
void vitals_task(void* pvParameters);
void display_task(void* pvParameters);
void alert_task(void* pvParameters);
