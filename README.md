# AviNet

An IoT-based automated feeding and watering system for quail and chick farms, built around an ESP32. Capstone project.

## What it does
- Measures the feed and water levels with two HC-SR04 ultrasonic sensors and converts them to a 0-100% level.
- Measures cage temperature and humidity with a DHT11.
- Dispenses feed by opening a gate with an SG90 servo for a set time.
- Runs water pumps through a relay module, and blocks them when the water level is too low.
- Sends readings to the Blynk mobile app and lets the farmer trigger feeding and watering from the app.

## Hardware
- ESP32 dev board (ESP32 Dev Module in Arduino IDE)
- 2x HC-SR04 ultrasonic sensors (Echo pins use a 1k + 2k voltage divider)
- DHT11 temperature and humidity sensor
- 2x SG90 micro servos
- 2-channel relay module and 2x 5V USB mini water pumps (separate 5V supply)

## Pin connections
| ESP32 pin | Connected to |
| --- | --- |
| D5 / D18 | Feed sensor Trig / Echo |
| D19 / D21 | Water sensor Trig / Echo |
| D4 | DHT11 data |
| D22 | Servo A (feed gate) |
| D23 | Servo B |
| D25 / D26 | Relay IN1 / IN2 (pumps) |
| VIN (5V) | Sensors, servos, relay VCC |
| 3V3 | DHT11 VCC |
| GND | All grounds, shared with the pump supply |

## How to run
1. Install Arduino IDE and the ESP32 board package (by Espressif).
2. Install the libraries: **DHT sensor library** (Adafruit), **Adafruit Unified Sensor**, **ESP32Servo**, and **Blynk**.
3. Copy `secrets.example.h` to `secrets.h` and enter your Blynk and Wi-Fi details.
4. Measure your containers and set the four `*_FULL_CM` / `*_EMPTY_CM` values in `AviNet.ino`.
5. Select **ESP32 Dev Module** and your COM port, then upload.
6. Open the Serial Monitor at 115200 baud.

## Testing from the Serial Monitor
| Key | Action |
| --- | --- |
| 1 / 2 | Open servo A / B |
| 3 / 4 | Run pump 1 / 2 |

## Blynk datastreams
| Pin | Use |
| --- | --- |
| V0 | Feed button |
| V1 | Water button |
| V2 | Feed level (%) |
| V3 | Water level (%) |
| V4 | Temperature and humidity (text) |
