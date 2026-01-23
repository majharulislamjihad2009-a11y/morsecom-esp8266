# Morsecom-ESP8266
A Minimal Three-Button Morse Messenger for Telegram (ESP8266 + SSD1306 OLED)

---

## Overview
Morsecom-ESP8266 is a compact embedded messenger that lets a user compose text using Morse code (DOT/DASH buttons), convert it to characters, and send the message to Telegram over Wi-Fi. Incoming Telegram messages can be shown on a 128×64 SSD1306 OLED.

The project is intentionally minimal: a small display, three buttons, and a buzzer. The focus is real-time responsiveness, clean state-driven UI logic, and reliable network messaging on constrained hardware.

---

## Why this device exists
Most modern communication requires a keyboard or touchscreen. This project explores a different interaction model: meaningful messaging with only three buttons. It is a practical demonstration of embedded systems engineering, real-time input design, and tight hardware–software integration.

This device can be useful for:
- Learning and practicing Morse in a practical way
- Studying minimal human–computer interaction patterns
- Building low-cost IoT messaging terminals
- Demonstrating real-time input + network communication on microcontrollers

---

## Features
- Real-time Morse input with DOT and DASH buttons
- ENTER-based conversion and sending workflow
- Telegram message sending via Bot API
- Incoming message display on OLED
- Cursor-based live typing preview
- Built-in Morse library menu
- Buzzer feedback for input and events
- State-machine UI structure

---

## Hardware and Wiring
Use an ESP8266 NodeMCU (ESP-12E) and a 0.96" SSD1306 OLED (I2C). Buttons are wired to GND and read using internal pull-ups.

| Component | Signal | ESP8266 GPIO | NodeMCU Label |
|----------|--------|--------------|---------------|
| OLED | SDA | GPIO5 | D1 |
| OLED | SCL | GPIO4 | D2 |
| DOT Button | Input | GPIO14 | D5 |
| DASH Button | Input | GPIO12 | D6 |
| ENTER Button | Input | GPIO13 | D7 |
| Buzzer | Output | GPIO15 | D8 |

Wiring diagram (same mapping as the table):


```
ESP8266 NodeMCU Wiring Layout
-------------------------------------------------

                 +----------------------+
                 |      NodeMCU         |
                 |                      |
 OLED SDA  ------| GPIO5   (D1)         |
 OLED SCL  ------| GPIO4   (D2)         |
 DOT BTN   ------| GPIO14  (D5) ----┐   |
 DASH BTN  ------| GPIO12  (D6) ----┤--- GND
 ENTER BTN ------| GPIO13  (D7) ----┘   |
 BUZZER (+) -----| GPIO15  (D8)         |
 GND ------------| GND                  |
 3.3V -----------| 3V3                  |
                 +----------------------+

Buttons use INPUT_PULLUP
Pressed = LOW
Released = HIGH
```

---

## Controls

- DOT        → append "."
- DASH       → append "-"
- ENTER      → convert or send
- LONG ENTER → clear input

---

## Installation

### Required Libraries

- Adafruit SSD1306  
- Adafruit GFX  
- UniversalTelegramBot  
- ArduinoJson  

### Steps

1. Open the project in Arduino IDE  
2. Select board: NodeMCU 1.0 (ESP-12E)  
3. Insert credentials:

```cpp
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

#define BOT_TOKEN "YOUR_BOT_TOKEN"
#define CHAT_ID   "YOUR_CHAT_ID"
```

4. Upload firmware to the ESP8266  

---

## Software Design

The firmware is built using:

- event-driven loop()
- state-machine based UI
- millis() timing for display and cursor updates
- Telegram Bot API over HTTPS
- lightweight memory usage suitable for ESP8266

The goal is to keep the system simple, readable, and maintainable while running reliably on constrained hardware.

---

## Current Limitations

At the moment, Telegram polling and some input-handling sections still use blocking operations.  
During network requests, the device may briefly pause and Morse input can feel less responsive.

This does not affect correctness, but it can introduce short delays in real-time typing.

This behavior is a known limitation of the current firmware version and will be addressed in future releases.

---

## Planned Improvements (Next Update)

- Replace blocking network calls with non-blocking or deferred polling
- Ensure fully continuous Morse input without pauses
- Refactor button handling to eliminate blocking loops
- Improve overall responsiveness
- Add message history scrolling
- Optional Wi-Fi configuration portal
- Cleaner modular code structure

The long-term objective is a completely non-blocking architecture where input, display, and network communication run concurrently without interfering with each other.

---

## Use Cases

- Morse learning and practice
- Minimal embedded communication device
- Human–computer interaction experiments
- Educational microcontroller project
- Demonstration of low-level real-time firmware design

---

## License

MIT License

---

## Author

void0tty  
Bangladesh

Focused on embedded systems, microcontroller programming, and building efficient real-world devices using minimal hardware.

