# LED-Control-Using-Bluetooth-Low-Energy-Arduino
# LED Control using Bluetooth Low Energy

This project demonstrates how to control LEDs wirelessly using Bluetooth Low Energy (BLE).  
The microcontroller acts as a BLE peripheral device and receives commands from a central device such as a smartphone.

## Features
- Wireless control of LEDs via BLE
- Communication using JSON messages
- Read, write and notify BLE characteristics
- Multiple LED control actions:
  - turn LED on/off
  - change brightness (PWM)
  - blinking effect
  - sweep intensity effect

## Technologies Used
- Arduino / ESP microcontroller
- Bluetooth Low Energy (BLE)
- ArduinoJson library
- PWM for LED brightness control

## How it works
The BLE server exposes characteristics that allow a central device to send JSON commands.  
Based on the received action (`getLEDs`, `getValue`, `setValue`, `blink`, `sweep`), the microcontroller performs different operations on the LEDs and sends back notifications with the current state.
