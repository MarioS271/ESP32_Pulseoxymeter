/**
 * @file sampling_task.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "tasks.h"
#include "include/pulseoxymeter.h"

// Priority 5 — runs on ISR-driven semaphore at 100 sps.
// No float math: ESP32-C3 has no FPU.
void sampling_task(void* pvParameters) {
    auto& ox = *static_cast<Pulseoxymeter*>(pvParameters);

    while (true) {
        if (!ox.max30102.wait_for_sample())
            continue;

        if (ox.max30102.beat_received()) {
            auto lk = ox.data.lock();
            lk->beat_detected = true;
        }

        {
            auto vitals = ox.max30102.get_vitals();
            if (vitals.has_value()) {
                auto lk = ox.data.lock();
                lk->heart_rate = static_cast<uint8_t>(vitals->heart_rate_bpm);
            }
        }

        {
            auto lk = ox.data.lock();
            lk->waveform_sample = static_cast<int32_t>(ox.max30102.current_sample().ir);
            lk->finger_present  = ox.max30102.finger_present();
        }
    }
}
