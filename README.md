# ESP32-S3 2.8" Capacitive/SPI Touch TFT & Smart Home Relay Hub

[![Platform: ESP32-S3](https://img.shields.io/badge/Platform-ESP32--S3-E7352C?style=flat-square&logo=espressif&logoColor=white)](https://github.com/ALWINTR/ESP32-S3-Touch-Web-Relay-Panel)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue?style=flat-square)](LICENSE)

ESP32-S3 interactive **2.8-inch ILI9341 SPI TFT** & **XPT2046 touchscreen** suite featuring an on-screen smart-home dual-relay control interface synchronized with an asynchronous **Wi-Fi Web Server**, plus an interactive multi-color touch canvas demo.

## Included Sketches & Docs

- **`esp32_s3_relay_web_panel/esp32_s3_relay_web_panel.ino`**: Smart Home control UI on 2.8" TFT + dual relay outputs (`GPIO 1` Light, `GPIO 2` Fan) + SoftAP Web Hub (`ESP32-Smart-Home`).
- **`esp32_s3_2_8_touch_paint.ino`**: Full-screen touch paint interface with XPT2046 coordinate calibration.
- **`esp32_s3_relay_web_panel/ESP32_S3_Smart_Home_Project_Documentation.pdf`**: Complete wiring guide and architecture documentation.

## Hardware Pinout (ESP32-S3)

| Signal | ESP32-S3 GPIO | Function |
| :--- | :--- | :--- |
| `TFT_CS` / `DC` / `RST` | `10` / `9` / `8` | ILI9341 SPI Control |
| `MOSI` / `SCLK` / `MISO` | `11` / `12` / `13` | Shared Hardware SPI Bus |
| `T_CS` / `T_IRQ` | `4` / `5` | XPT2046 Touch Controller |
| `RELAY 1` / `RELAY 2` | `1` / `2` | Active-HIGH Smart Home Relays |
