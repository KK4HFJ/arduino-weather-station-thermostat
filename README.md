# Arduino Weather Station / Thermostat

SHT21 temperature and humidity on a 20x4 character LCD, with an RGB LED (and optional relays) showing heat / cool / comfort. The 2010 original that later grew into the TFT and web-server versions.

Instructable: [The Arduino Weather Station / Thermostat](https://www.instructables.com/The-Arduino-Weather-Station-Thermostat/)
Author: Steve Spence, KK4HFJ — <https://kk4hfj.com/>

Later versions: [arduino-tft-thermostat](https://github.com/KK4HFJ/arduino-tft-thermostat) · [arduino-weather-web-server](https://github.com/KK4HFJ/arduino-weather-web-server)

## Contents

| Path | What it is |
|---|---|
| `firmware/WeatherThermostat/WeatherThermostat.ino` | Cleaned-up sketch, same wiring. Reads the SHT21 directly (no library needed). Compiles in CI for Uno and Mega. |
| `firmware/Ds1307Clock/Ds1307Clock.ino` | DS1307 clock on a 16x2 LCD (step 6), updated for current Arduino releases. Set the time over the serial monitor: `T2026-12-25 09:42:00`. Compiles in CI; not yet run on hardware. |
| `legacy/weather_thermostat_2010.ino` | Step 5 sketch as published, `#include` targets restored. Needs [LibHumidity](https://github.com/moderndevice/LibHumidity). |
| `legacy/ds1307_clock_2010.ino` | Step 6 clock sketch as published in October 2010. Uses `Wire.send()`/`Wire.receive()`, which current Arduino releases no longer have. |

## Hardware

| Part | Connection |
|---|---|
| 20x4 LCD (HD44780) | RS D12, RW D11, E D10, D4–D7 → D5, D4, D3, D2; backlight (pin 15) D13 |
| SHT21 breakout (HTU21D and Si7021 work too) | SDA, SCL (Uno A4/A5, Mega 20/21), **3.3 V**, GND |
| RGB LED, common anode | anode via 270 Ω to +5 V; red D9, blue D8, green D7 |
| Relays, optional | heat D6, cool A0 (active HIGH; set `RELAY_ON LOW` for active-LOW boards) |

The SHT21 is a 3.6 V-max part. Use a breakout with its own regulator and level-shifted I2C (most HTU21D/Si7021 boards are), or power it from 3.3 V with I2C pull-ups to 3.3 V.

## Review findings (2010 code)

| # | Issue | Effect | Fix |
|---|---|---|---|
| 1 | Depends on LibHumidity (Modern Device), a separate download from 2010 | Can't be installed from the Library Manager | SHT21 read directly: trigger, wait, read 3 bytes, CRC-8 check |
| 2 | Heat branch writes `GreenLEDPin LOW` with comment "Green LED off" | Common-anode LED: LOW = on, so "heat" lights red **and** green (yellow) | `setLed()` drives all three from one mode value |
| 3 | A3 (pin 17) driven HIGH as sensor VCC; header says "VCC to 3v (not 5v)" | 5 V on a 3.6 V-max sensor unless the breakout has a regulator | Pin power off by default (`POWER_FROM_PINS 0`), with a warning |
| 4 | Pins 16/17 used as sensor power after moving to a Mega | On a Mega 16/17 are TX2/RX2, not A2/A3, so the sensor gets no power | Uses `A2`/`A3` names when enabled; Mega I2C is 20/21 |
| 5 | `lcd.begin()` and `lcd.clear()` every pass of `loop()` | Display blanks and flickers every 20 s | `lcd.begin()` once in `setup()`, fixed-width fields |
| 6 | Each value read 2–3 times per pass (`GetTemperatureF()` called in every `if`) | Three slow I2C conversions where one would do; readings can disagree within a pass | Read once, use the variable |
| 7 | No hysteresis around 60 °F / 75 °F | Output toggles every update when the room sits at a set point | 1 °F band |
| 8 | No error handling | A missing sensor shows garbage and can call for heat | CRC/NAK → `----` on the LCD, no heat or cooling |
| 9 | Instructables strips `<...>` from `#include` | Pasted code fails | Restored in `legacy/` |

## License

MIT — see [LICENSE](LICENSE).
