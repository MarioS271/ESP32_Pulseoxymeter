/**
 * @file alert_task.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "tasks.h"
#include "include/pulseoxymeter.h"

// Priority 4 — checks for beat flag every 10 ms and drives LED/buzzer.
void alert_task(void* pvParameters) {
    auto& ox = *static_cast<Pulseoxymeter*>(pvParameters);

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(10));

        bool beat = false;
        {
            auto lk = ox.data.lock();
            if (lk->beat_detected) {
                beat = true;
                lk->beat_detected = false;
            }
        }

        if (beat) {
            ox.led_and_buzzer.pulse();
        }
    }
}
