# Muscle Fatigue Monitor

Real-time muscle oxygen saturation (SmO₂) measurement system using near-infrared spectroscopy (NIRS) and Bluetooth Low Energy (BLE) transmission.

## How it works

The system illuminates the muscle with RED (660 nm) and IR (850 nm) LEDs alternately. It analyzes the reflected light to calculate how much hemoglobin is oxygenated (O₂Hb) and how much is deoxygenated (HHb). The result is SmO₂: the percentage of muscle oxygen at each moment.

## Files

- main.cpp — Entry point, initialization, and FreeRTOS tasks
- ble.cpp / ble.h — BLE server and notification sending
- processing.cpp / processing.h — Filtering, SmO₂ calculation, and baseline management
- interficie.py — Graphical interface in Python
- ProPrj_Fatiga muscular_2026-05-19.epro — Hardware PCB design project
  - Main PCB — Main board containing the ESP32, ADC, LED drivers, voltage regulator, π filters, anti-aliasing filters, and decoupling capacitors.
  - Optical PCB — Optical board containing the RED and IR LEDs, photodiode, and transimpedance amplifier (TIA).

## Hardware

- Microcontroller: ESP32
- ADC: AD7172-2 via SPI at 500 SPS
- RED LED: GPIO 25
- IR LED: GPIO 26
- DRDY pin: GPIO 19

## Software

FreeRTOS Tasks:
- TaskAcquisition (Core 1, priority 3) — Reads the ADC using the DRDY interrupt
- TaskProcessing (Core 0, priority 2) — Calculates SmO₂ every 500 ms
- TaskBLE (Core 0, priority 1) — Sends the result via Bluetooth

## How to run

### Firmware

1. Open the project with PlatformIO or Arduino IDE
2. Compile and upload it to the ESP32
3. Open the serial monitor at 115200 baud

### Python Interface

python interficie.py
