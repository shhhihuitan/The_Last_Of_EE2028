# Hardware Setup Guide

## 1. Development Board

The project was implemented using the **B-L4S5I-IOT01A Discovery Board**, featuring the STM32L4S5VITx Arm Cortex-M4 microcontroller.

The system uses onboard sensors and peripherals together with external Grove-style input modules.

## 2. Onboard Hardware

| Component | STM32 Pin | Function |
|---|---|---|
| USER pushbutton | PC13 | External interrupt input |
| HTS221 Data Ready | PD15 | External interrupt input |
| Accelerometer | Onboard | Drone orientation detection |
| Magnetometer | Onboard | Magnetic field measurements |
| Gyroscope | Onboard | Angular motion measurements |
| Pressure sensor | Onboard | Environmental measurements |
| HTS221 | Onboard | Temperature and humidity |
| OLED display | PB8 / PB9 | I²C1 communication |
| LED2 | PB14 | Gameplay status indication |
| USART1 TX | PB6 | UART transmission |
| USART1 RX | PB7 | UART reception |

## 3. External Sensor Connections

The firmware uses the following Arduino-compatible board connections:

| External Component | Board Header | STM32 Pin | Peripheral |
|---|---|---|---|
| IR sensor output | A0 | PC5 | Digital GPIO |
| Sound sensor output | A1 | PC4 | ADC1 Channel 13 |
| Buzzer signal | D3 | PB0 | TIM3 Channel 3 PWM |

### IR Sensor

- Connected through the A0 input.
- Uses PC5 as the digital input.
- The current firmware interprets a LOW input as detection.

### Sound Sensor

- Connected through the A1 input.
- Uses PC4 / ADC1 Channel 13.
- Configured for 12-bit analogue conversion.
- Multiple samples are collected to evaluate sound-level variation.

### Buzzer

- Connected through the D3 output.
- Uses PB0 / TIM3 Channel 3.
- Timer PWM is used to generate different buzzer frequencies.

## 4. Communication Interfaces

| Interface | Pins | Purpose |
|---|---|---|
| I²C1 | PB8 (SCL), PB9 (SDA) | OLED communication |
| I²C2 | Board sensor bus | Onboard sensor communication |
| USART1 | PB6 (TX), PB7 (RX) | UART telemetry and notifications |
| GPIO EXTI | PC13, PD15 | Button and HTS221 interrupts |
| ADC1 | PC4 | Analogue sound acquisition |
| TIM3 PWM | PB0 | Buzzer output |

## 5. Important Wiring Notes

- Follow the pin labels and connection requirements of the actual sensor modules.
- Ensure the external modules and STM32 board share a common ground.
- Check the sensor module's supply-voltage and signal-level requirements before connecting it.
- Do not assume that a module's 5 V output is safe for an STM32 input.
- Avoid changing the pin assignments without updating the corresponding firmware configuration.

**Note:** This guide documents the pin assignments configured in the supplied firmware. It is not a complete electrical schematic. Consult the board and individual module documentation for power, connector and electrical specifications.
