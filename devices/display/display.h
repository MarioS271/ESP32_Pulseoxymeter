/**
 * @file display.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#pragma once

#include <esp_lcd_panel_ssd1306.h>
#include "include/log_sources.h"
#include "include/hal/i2c.h"
#include "lib/logger/logger.h"

namespace Device {
    class Display {
    private:
        static constexpr const char* TAG = "Device::Display";
        static constexpr log_source LOG_SOURCE = LOG_SOURCE_DEVICE_DISPLAY;

        static constexpr uint8_t I2C_ADDRESS = 0x3C;
        static constexpr uint8_t WIDTH = 128;
        static constexpr uint8_t HEIGHT = 64;
        static constexpr uint8_t CHAR_WIDTH = 8;
        static constexpr uint8_t CHAR_HEIGHT = 8;
        static constexpr uint8_t MAX_COLUMNS = WIDTH / CHAR_WIDTH;
        static constexpr uint8_t MAX_ROWS = HEIGHT / CHAR_HEIGHT;

        static constexpr uint8_t font8x8[128][8] = {
            #include "display_font.inc.h"
        };

        const HAL::I2C::Controller& i2c;

        uint8_t* display_buffer;
        uint8_t cursor_column;
        uint8_t cursor_row;

        esp_lcd_panel_handle_t panel_handle;
        esp_lcd_panel_io_handle_t io_handle;

    public:
        explicit Display();
        ~Display();

        /**
         * @brief Configures the LCD panel and all I2C components related to the display
         */
        void initialize();

        /**
         * @brief Shuts down the LCD panel and the according I2C device
         */
        void shutdown();

        /**
         * @brief Clears the display
         */
        void clear();

        /**
         * @brief Writes text to the display buffer at the current cursor position
         * @note This does not change anything on the display, only on the internal display buffer
         *
         * @param text The text to write to the display
         */
        void write_text(const char* text);

        /**
         * @brief Sets the position of the cursor
         *
         * @param column The target column, ranging from 0 to 15
         * @param row The target row, ranging from 0 to 7
         */
        void set_cursor_position(uint8_t column, uint8_t row);

        /**
         * @brief Sets the state of a specific pixel on the display
         *
         * @param x_pos The x position of the pixel to set
         * @param y_pos The y position of the pixel to set
         * @param state The new state of the target pixel
         */
        void set_pixel(uint8_t x_pos, uint8_t y_pos, bool state);

        /**
         * @brief Draws a line on the display
         *
         * @param x1 The x position of the start point
         * @param y1 The y position of the start point
         * @param x2 The x position of the end point
         * @param y2 The y position of the end point
         */
        void draw_line(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);

        /**
         * @brief Writes the display buffer to the display
         */
        void write_buffer_to_display();

    public:
        template <typename buffer_type, uint16_t samples>
        class Graph {
        private:
            static constexpr const char* TAG = "Device::Display::Graph";
            static constexpr log_source LOG_SOURCE = LOG_SOURCE_DISPLAY_GRAPH;

            buffer_type buffer[samples];

            uint8_t height;
            uint8_t x_pos;
            uint8_t y_pos;

            uint16_t write_pointer;
            bool is_filled;

        public:
            explicit Graph(const uint8_t height, const uint8_t x_pos, const uint8_t y_pos) :
                buffer{},
                height(height),
                x_pos(x_pos),
                y_pos(y_pos),
                write_pointer(0),
                is_filled(false)
            {
                LOGD("Constructor called");
            }
            ~Graph() {
                LOGD("Destructor called");
            }

            /**
             * @brief Pushes new data to the graph
             * @note If the graph already contains the max amount of samples, the oldest samples will be overwritten
             */
            void push(buffer_type sample) {
                buffer[write_pointer] = sample;

                write_pointer++;
                if (write_pointer >= samples) {
                    is_filled = true;
                    write_pointer = 0;
                }
            }

            /**
             * @brief Renders the graph to the display buffer of the given display device
             */
            void render_to_display_buffer(Display& display) const {
                const uint16_t count = is_filled ? samples : write_pointer;

                if (count == 0)
                    return;

                buffer_type min_value = buffer[0];
                buffer_type max_value = buffer[0];

                for (uint16_t i = 1; i < count; ++i) {
                    if (buffer[i] < min_value) min_value = buffer[i];
                    if (buffer[i] > max_value) max_value = buffer[i];
                }

                const float range = static_cast<float>(max_value - min_value);
                if (range < 0.001f) return; // flat signal, nothing to draw

                const float scale = (height - 1) / range;

                // Render in ring order (oldest -> newest = left -> right)
                const uint16_t start = is_filled ? write_pointer : 0;

                uint8_t prev_px = x_pos;
                uint8_t prev_py = y_pos + (height - 1) - static_cast<uint8_t>((static_cast<float>(buffer[start] - min_value)) * scale);

                for (uint16_t i = 1; i < count; i++) {
                    const uint16_t idx = (start + i) % samples;
                    const uint8_t px = x_pos + i;
                    const uint8_t py = y_pos + (height - 1) - static_cast<uint8_t>((static_cast<float>(buffer[idx] - min_value)) * scale);

                    display.draw_line(prev_px, prev_py, px, py);

                    prev_px = px;
                    prev_py = py;
                }
            }
        };
    };
}
