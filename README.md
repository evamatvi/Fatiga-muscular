# Monitor de Fatiga Muscular

Sistema de mesura de la saturació d'oxigen muscular (SmO2) en temps real mitjançant espectroscòpia de proper infraroig (NIRS) i transmissió Bluetooth Low Energy (BLE).

## Com funciona

El sistema il·lumina el múscul amb LEDs RED (660 nm) i IR (850 nm) de manera alternada. Analitza la llum reflectida per calcular quanta hemoglobina està oxigenada (O2Hb) i quanta no (HHb). El resultat és la SmO2: el percentatge d'oxigen muscular en cada moment.

## Fitxers

- main.cpp — Punt d'entrada, inicialització i tasques FreeRTOS
- ble.cpp / ble.h — Servidor BLE i enviament de notificacions
- processing.cpp / processing.h — Filtratge, càlcul de SmO2 i gestió del baseline
- interficie.py — Interfície gràfica en Python

## Hardware

- Microcontrolador: ESP32
- ADC: AD7172-2 via SPI a 500 SPS
- LED RED: GPIO 25
- LED IR: GPIO 26
- Pin DRDY: GPIO 19

## Tasques FreeRTOS

- TaskAcquisition (Core 1, prioritat 3) — Llegeix l'ADC per interrupció DRDY
- TaskProcessing (Core 0, prioritat 2) — Calcula SmO2 cada 500 ms
- TaskBLE (Core 0, prioritat 1) — Envia el resultat per Bluetooth

## Com executar

### Firmware

1. Obre el projecte amb PlatformIO o Arduino IDE
2. Compila i carrega a l'ESP32
3. Obre el monitor serial a 115200 baud

### Interfície Python

pip install bleak matplotlib
python interficie.py
