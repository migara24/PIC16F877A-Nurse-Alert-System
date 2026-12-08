# 10-Bed Nurse Alert System (PIC16F877A)

A functional proof-of-concept bedside call system designed for hospital wards, built around the **PIC16F877A** microcontroller using **mikroC PRO for PIC** and **Proteus**.

## System Overview
- **Microcontroller:** PIC16F877A (20 MHz crystal oscillator)
- **Display Interface:** 16x2 Character LCD driven via PCF8574 I2C backpack (`100 kHz`, address `0x7E`)
- **Inputs:** 10 independent bed push buttons (`RA0–RA5`, `RB0–RB3`) + 1 nurse reset button (`RD6`) with `1.2kΩ` external pull-down resistors
- **Alert Output:** 5V active buzzer switched via a **BC547 NPN transistor** (`RD7`) with a `1kΩ` base current-limiting resistor

## Key Features
- **Pin Optimization:** Uses hardware MSSP I2C (`RC3` SCL, `RC4` SDA) to control the LCD with 2 wires instead of 6+ parallel lines.
- **Noise Immunity:** External pull-down resistors eliminate floating-pin false triggers.
- **State-Latching Firmware:** Software flags keep the active bed number latched on the LCD until a nurse clears the alert via the reset button.

## Proteus Simulation Results
### System Ready State
![System Ready State](NAS.jpeg)

### Active Bed Alert State
![Active Bed Alert State](NAS2.jpeg)
