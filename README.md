# morsecom-esp8266
ESP8266 based Morse communication device using Telegram

# morsecom-esp8266

MorseCom is an ESP8266-based Morse communication device that allows users to type messages using Morse code buttons and send them via a Telegram bot, with real-time feedback on an OLED display.

## Project Status
Work in progress.  
This repository was initialized to build and iterate on the core idea step by step.

## Features (Planned & In Progress)
- ESP8266 NodeMCU based system
- Morse input using physical buttons (DOT / DASH / ENTER)
- Manual Morse-to-text conversion (no auto convert)
- Send messages via Telegram Bot API
- OLED (SSD1306) user interface
- Multi-recipient (admin + friends) support
- Non-blocking, responsive firmware design

## Hardware Used
- ESP8266 NodeMCU 1.0
- SSD1306 OLED display (I2C)
- Push buttons (for Morse input)
- Buzzer
- Breadboard and jumper wires

## Basic Pin Mapping (Planned)
| Function | GPIO |
|--------|------|
| OLED SDA | GPIO5 |
| OLED SCL | GPIO4 |
| DOT Button | GPIO14 |
| DASH Button | GPIO12 |
| ENTER Button | GPIO13 |
| Buzzer | GPIO15 |

## Motivation
This project is built as a learning-focused and experimental communication system,
combining embedded systems, human–computer interaction, and networking using Telegram.

## Roadmap
- [x] Repository initialization
- [ ] Stable button input handling
- [ ] Morse parser integration
- [ ] Telegram send and receive logic
- [ ] OLED UI polish
- [ ] Documentation and wiring diagram

## Security Note
Secrets such as WiFi credentials and Telegram bot tokens will never be committed.
They will be kept in local configuration only.

## License
License will be added later.

---

Author: void0tty  
GitHub: https://github.com/void0tty
