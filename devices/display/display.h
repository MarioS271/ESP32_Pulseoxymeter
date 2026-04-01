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

class Robot;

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
         * @brief Writes the display buffer to the display
         */
        void write_buffer_to_display();
    };
}
