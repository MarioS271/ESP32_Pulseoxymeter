/**
 * @file display_task.cpp
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "tasks.h"
#include "include/pulseoxymeter.h"
#include <stdio.h>

// Priority 1 — refreshes display every 500 ms.
void display_task(void* pvParameters) {
    auto& ox = *static_cast<Pulseoxymeter*>(pvParameters);

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(500));

        uint8_t heart_rate;
        uint8_t spo2;
        {
            auto lk = ox.data.lock();
            heart_rate = lk->heart_rate;
            spo2       = lk->spo2;
        }

        ox.display.clear();

        // Row 0: heart rate (0 = no valid reading)
        ox.display.set_cursor_position(0, 0);
        if (heart_rate > 0) {
            char buf[16];
            snprintf(buf, sizeof(buf), "BPM: %d", heart_rate);
            ox.display.write_text(buf);
        } else {
            ox.display.write_text("BPM: --");
        }

        // Row 1: SpO2 (0 = no finger / not yet available)
        ox.display.set_cursor_position(0, 1);
        if (spo2 > 0) {
            char buf[16];
            snprintf(buf, sizeof(buf), "SpO2: %d%%", spo2);
            ox.display.write_text(buf);
        } else {
            ox.display.write_text("SpO2: --");
        }

        ox.display.write_buffer_to_display();
    }
}
