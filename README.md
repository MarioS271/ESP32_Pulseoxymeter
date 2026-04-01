# Pulse Sensor and Oxymeter

An ESP-IDF based ESP32 firmware for a DIY pulse oxymeter.
It uses an ESP32-C3 Supermini combined with a MAX30102 pulseoxymeter to measure SPO2 and heart rate, which
then get displayed and plotted onto a SSD1306 display. Also, there are an active piezo buzzer and an LED for
visual and auditory feedback.

This project was created using PlatformIO, NOT the native ESP-IDF. To properly build and/or use this firmware, 
I would recommend using CLion with the PlatformIO plugin for developing, but VSCode with PlatformIO
is perfectly fine too.

<br><hr><br>
This project is licensed under the **GNU Affero General Public License v3.0**. See the [LICENSE](LICENSE) file for details.