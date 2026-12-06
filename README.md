# NIAT Buddy – Desk Companion

An ESP32-based interactive desktop companion featuring animated Mochi-style expressions, touch interaction, a clock, alarms, sound and light feedback, motivational quotes, and a small OLED platform-jumping game.

> **Project status:** This repository contains the Mochi Jump firmware and animation data. The Mochi Jump revision should be compiled and tested on the target hardware before treating every feature as verified. The project is a prototype, not a finished consumer product.

## Contents

```text
NIAT_Buddy_Desk_Companion/
├── NIAT_Buddy_Desk_Companion.ino   # Main ESP32 Arduino sketch
├── MochiAnimations.h           # Monochrome OLED animation frames in flash
├── README.md                   # Project documentation
└── .gitignore                  # Ignore generated/local Arduino files
```

Keep `NIAT_Buddy_Desk_Companion.ino` and `MochiAnimations.h` in the same folder. The Arduino IDE sketch folder should have the same name as the `.ino` file.

## Features

- **Animated expressions:** 15 monochrome Mochi-style reactions displayed on a 128×64 OLED.
- **Touch interaction:** Single tap changes the expression; double tap opens the clock; a long press opens the menu.
- **Mochi Jump game:** Mochi moves horizontally, bounces on platforms, and can receive a jump boost from a tap. The score increases as the player climbs.
- **Best score:** The best game score is saved in ESP32 Preferences (non-volatile storage).
- **Game feedback:** Falling ends the game, flashes the red traffic-light output, and plays a buzzer tone. Tap to retry; long press to leave the game.
- **Clock:** Shows time and date when time has been synchronized.
- **Alarm:** Alarm settings are stored in ESP32 Preferences. The alarm uses the OLED, buzzer, and red light; touch stops it.
- **Phone setup page:** The ESP32 creates a Wi-Fi access point and hosts a local page for phone-based time synchronization and alarm setup.
- **Birthday reaction:** The dancing expression plays a birthday melody with animated light effects.
- **Daily quote:** A short motivational quote can be opened from the menu.
- **Light feedback:** The green, yellow, and red outputs respond to expressions and events.

## Hardware

| Component | Purpose |
|---|---|
| ESP32 DevKit (ESP32-WROOM-style development board) | Main controller and Wi-Fi access point |
| 128×64 SSD1306 I²C OLED | Expressions, clock, menu, alarm and game display |
| TTP223 touch sensor | User input |
| Passive buzzer module | Sound effects, melodies and alarm |
| 3-channel traffic-light LED module | Red/yellow/green visual feedback |
| Optional single LED + resistor | Additional visual feedback |
| USB 5V supply | Power for the prototype |

### Wiring

| Module pin | ESP32 connection |
|---|---:|
| OLED GND | GND |
| OLED VCC | 3V3 |
| OLED SCL | GPIO 22 |
| OLED SDA | GPIO 21 |
| TTP223 OUT | GPIO 27 |
| TTP223 VCC | 3V3 |
| TTP223 GND | GND |
| Buzzer signal (S) | GPIO 26 |
| Buzzer VCC (V) | 3V3 |
| Buzzer GND (G) | GND |
| Traffic light Green | GPIO 18 (through its current-limiting resistor) |
| Traffic light Yellow | GPIO 19 (through its current-limiting resistor) |
| Traffic light Red | GPIO 23 (through its current-limiting resistor) |
| Optional LED | GPIO 25 through a 220–330 Ω resistor |

**Wiring notes:** The firmware assumes the traffic-light channels are active-HIGH. Use a separate current-limiting resistor for each LED channel unless the module already includes them. Confirm the pinout of your exact module before powering it. Do not connect a bare LED directly to an ESP32 GPIO without a resistor.

## Software requirements

- Arduino IDE 2.x (or a compatible Arduino IDE release)
- ESP32 board package by Espressif Systems
- `Adafruit GFX Library`
- `Adafruit SSD1306`

The sketch also uses ESP32-core libraries: `WiFi`, `WebServer`, `Preferences`, `Wire`, and the time functions. These are included with the ESP32 Arduino core; they do not need separate Library Manager installation.

## Arduino IDE setup and upload

1. Download or clone this repository.
2. Open `NIAT_Buddy_Desk_Companion/NIAT_Buddy_Desk_Companion.ino` in Arduino IDE.
3. Confirm `MochiAnimations.h` remains in the same sketch folder.
4. Install **Adafruit GFX Library** and **Adafruit SSD1306** from Library Manager.
5. Connect the ESP32 using a USB data cable.
6. Select **Tools → Board → ESP32 Arduino → ESP32 Dev Module** (or the exact board variant you use).
7. Select the correct COM port.
8. Select **Tools → Partition Scheme → Huge APP (3MB No OTA / 1MB SPIFFS)** if available. This sketch includes substantial animation data stored in flash and may exceed the default application partition.
9. Click **Verify** first. If compilation succeeds, click **Upload**.
10. Open Serial Monitor at **115200 baud** to view startup messages.

The Huge APP partition setting is important for this animation-heavy build. Menu names can vary slightly by ESP32 board-package version.

## Wi-Fi and phone setup

The public version intentionally does not contain personal home Wi-Fi credentials.

At the top of the sketch, find:

```cpp
const char* WIFI_NAME = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
```

Replace these placeholders with your own network name and password **in your local copy only** if you want the ESP32 to connect to your home Wi-Fi for internet time synchronization. Do not commit your real credentials to a public repository. If you leave the placeholders unchanged, the phone hotspot and phone-based time synchronization remain available.

The firmware creates a setup access point:

- **Wi-Fi name:** `NIATBuddy`
- **Default password in this prototype:** `buddy1234`
- **Local webpage:** `http://192.168.4.1`

Connect a phone to the `NIATBuddy` network, then open the local webpage. Use its time-sync and alarm controls. The default access-point password is visible in the source code; change it before any public demonstration or deployment where unauthorized access is a concern. The local web interface is a prototype and does not implement user authentication.

## Controls

| Current mode | Input | Action |
|---|---|---|
| Face | Single tap | Move to the next expression |
| Face | Double tap | Open the clock |
| Face | Long press | Open the menu |
| Menu | Tap | Move to the next menu item |
| Menu | Long press | Select the highlighted item |
| Mochi Jump | Tap | Give Mochi a jump boost; on game-over screen, retry |
| Mochi Jump | Long press | Exit to the face screen |
| Clock / quote / phone help | Tap or long press | Return to the face screen |
| Alarm ringing | Touch | Stop the alarm |

The menu includes **Mochi Jump**, **Daily Quote**, **Phone Alarm**, and **Exit**.

## How Mochi Jump works

The game is rendered directly on the 128×64 OLED. The firmware updates the player position, applies vertical movement, checks for platform landings, scrolls the platforms as Mochi climbs, and increments the score. A tap applies an upward boost. When Mochi falls below the play area, the game-over state is shown and the best score is saved using the ESP32 Preferences API.

## Architecture

```text
TTP223 touch sensor ─┐
Phone setup webpage ─┼──> ESP32 DevKit ───> SSD1306 OLED
Wi-Fi / time sync ──┘       │              Buzzer
                            ├────────────> Traffic-light LEDs
                            └────────────> Optional LED

USB 5V ──> ESP32 development board ──> regulated 3.3V / board outputs
```

- **Sensing/input:** TTP223 touch sensor and HTTP requests from the phone webpage.
- **Processing:** ESP32 firmware written in Arduino C++ using event, timing, game, alarm, and display logic.
- **Outputs:** OLED, buzzer, traffic-light LEDs, and optional LED.
- **Persistence:** ESP32 Preferences stores alarm settings and the best game score.
- **Connectivity:** Wi-Fi access point for the local phone page; optional home Wi-Fi for NTP time synchronization.
- **AI:** The current firmware uses programmed/rule-based logic. It does not run a trained machine-learning model.

## Troubleshooting

### OLED stays blank

1. Test the OLED by itself with the ESP32 before reconnecting other modules.
2. Check GND→GND, VCC→3V3, SDA→GPIO 21, and SCL→GPIO 22.
3. Run an I²C scanner. This sketch expects address `0x3C`; some modules use `0x3D` and would require changing `OLED_ADDRESS`.
4. Confirm the display controller is SSD1306. Some visually similar modules use SH1106 and need a different library/driver.
5. Inspect solder joints for bridges, cold joints, or broken pads.

### Sketch does not fit in the application partition

Select **Huge APP (3MB No OTA / 1MB SPIFFS)** under Tools → Partition Scheme, then compile again.

### Phone page does not open

Connect the phone to the `NIATBuddy` access point first, then browse to `http://192.168.4.1`. Keep the phone connected to that access point while using the page.

### Time is not correct

Use the phone page to synchronize the time, or configure valid home Wi-Fi credentials locally to allow NTP synchronization. The configured timezone is India Standard Time (UTC+05:30).

## Known limitations and validation notes

- This is a student prototype intended for experimentation and demonstration.
- The public sketch has home Wi-Fi credentials replaced with placeholders; configure them locally if required.
- The default access-point password is a prototype default and should be changed before deployment.
- The phone webpage does not use authentication or HTTPS; do not expose it to an untrusted network.
- The Mochi Jump code revision in this repository must be compiled and tested on the actual ESP32/OLED hardware before claiming full validation. Hardware behavior can vary by module and wiring.
- No temperature sensor is part of this hardware build.

## Animation artwork and attribution

`MochiAnimations.h` contains converted monochrome frame data derived from Mochi GIF artwork. The artwork remains the property of its original rights holder, Dasai. This repository does not claim ownership of that artwork or grant rights to commercially redistribute it. Check the original artwork/source terms and obtain permission from the rights holder before commercial use or redistribution of the artwork.

## Contributing

For changes, please keep the `.ino` sketch and `MochiAnimations.h` together. Test compilation with the ESP32 board package and the Huge APP partition before submitting a change. Include the board model, library versions, compile result, and hardware test notes in bug reports.

## 📸 Project Media & Demonstrations

Explore the complete development and working demonstrations of NIAT Buddy.

| Resource | Description |
|---|---|
| 📷 Prototype Images | Actual photographs of the NIAT Buddy hardware and enclosure |
| 🎥 Working Videos | Videos demonstrating animations, touch interactions, clock and alarms |
| 🚀 Project Demo | Complete demonstration of NIAT Buddy and the Mochi Jump game |
| 🔌 Hardware & Circuit | Wiring, electronics connections and hardware development |

**Google Drive:** [View All Project Photos](https://drive.google.com/file/d/1DIx1S5Aiel_oy2ifbI0c5DzMf2QI_av4/view?usp=drivesdk)
**Google Drive:** [View All Project Videos](https://drive.google.com/drive/folders/1zEUWypihMtALnWNpJ3I2ThL1a_esuQr_?usp=sharing)
**Google Drive:** [View All Project 3D files](https://drive.google.com/drive/folders/1OsaP_GMUpyqTs5Sy_KlvA9kFrrGJ253y?usp=drive_link)
### Project Highlights
- Hardware prototype and assembly
- OLED animations and Mochi expressions
- Touch-based interactions
- Clock and alarm functionality
- Mochi Jump mini-game
- Final working demonstration

## Credits

- Project: **NIAT Buddy – Desk Companion**
- Platform: ESP32 / Arduino framework
- Display libraries: Adafruit GFX and Adafruit SSD1306
- Mochi animation artwork: Dasai (rights remain with the original owner)
