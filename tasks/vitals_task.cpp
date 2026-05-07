/**
 * @file vitals_task.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "tasks.h"
#include "include/pulseoxymeter.h"

// Priority 3 — polls for new vitals every 100 ms.
void vitals_task(void* pvParameters) {
    auto& ox = *static_cast<Pulseoxymeter*>(pvParameters);

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));

        if (!ox.max30102.finger_present()) {
            auto lk = ox.data.lock();
            lk->spo2       = 0;
            lk->heart_rate = 0;
            lk->correlation = 0.0f;
            continue;
        }

        auto vitals = ox.max30102.get_vitals();
        if (vitals.has_value()) {
            auto lk = ox.data.lock();
            lk->spo2       = static_cast<uint8_t>(vitals->spo2_percent);
            lk->heart_rate = static_cast<uint8_t>(vitals->heart_rate_bpm);
            lk->correlation = static_cast<float>(vitals->correlation);
        }
    }
}
