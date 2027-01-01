# The Last of EE2028

An STM32-based interactive drone-survival system developed for **NUS EE2028: Microcontroller Programming and Interfacing**.

Built in C for the **B-L4S5I-IOT01A Discovery Board** (STM32L4S5VITx, Arm Cortex-M4), the project integrates onboard sensors, external inputs, interrupt-driven acquisition, PWM alerts, UART telemetry and an OLED interface into a state-based game.

> **Project type:** Embedded systems / microcontroller firmware  
> **Platform:** STM32L4S5VITx  
> **Language:** C  
> **Development environment:** STM32CubeIDE

## Demonstration

![The Last of EE2028 project demonstration](docs/images/demo_thumbnail.jpg)

[Watch the full project demonstration (3 min 27 sec)](https://drive.google.com/file/d/1BJL551e-qX33L6ogTNOUG4cHyMABF9HH/view)

## What it does

The firmware has two operating modes:

- **Standby:** monitors and reports onboard sensor readings.
- **Battle:** activates the drone-survival gameplay, including threat detection, laser energy, drone attack detection and rescue logic.

A double press of the USER button switches between standby and battle. In battle mode, a single press operates the laser-energy mechanic.

### Key features

| Feature | Implementation |
|---|---|
| Multi-sensor monitoring | Accelerometer, magnetometer, gyroscope, pressure, temperature and humidity |
| Interrupt-driven HTS221 acquisition | Data-ready EXTI interrupt and non-blocking I²C reads |
| Sensor calibration | Reads HTS221 factory calibration coefficients during initialisation and reuses them to convert later measurements |
| Threat detection | Combines digital IR detection with analogue sound-level analysis |
| Prioritised threat states | Classifies conditions as safe, approaching, roaring or critical |
| Audio alerts | TIM3 PWM generates buzzer tones and different alert patterns |
| Drone attack and rescue | Accelerometer Z-axis condition triggers an attacked state and 10-second rescue countdown |
| Laser mechanic | USER-button input charges energy and fires when sufficient energy is available |
| Status display | OLED shows operating mode, energy and attack status |
| Telemetry | USART1 outputs sensor readings, threshold violations and system messages |

## Technical implementation

### 1. Sensor acquisition and calibration

The project uses the board-support drivers for the accelerometer, magnetometer, gyroscope, pressure sensor and HTS221 temperature/humidity sensor.

The HTS221 implementation is interrupt-driven:

1. The sensor is configured to assert a data-ready signal.
2. The PD15 EXTI interrupt flags that a new measurement is available.
3. The main application starts a non-blocking I²C memory read using `HAL_I2C_Mem_Read_IT()`.
4. HAL completion and error callbacks update the transfer state.
5. Raw readings are converted using factory calibration coefficients loaded during initialisation.

This avoids repeatedly reading the calibration registers for every measurement. The other onboard sensor readings are acquired through the ST board-support drivers.

### 2. Button input and event handling

The USER pushbutton is configured for external-interrupt input. The firmware applies a 50 ms debounce interval and uses a 500 ms timing window to distinguish single and double presses.

- **Single press:** activates the laser charging/firing logic during battle mode.
- **Double press:** switches between standby and battle, or clears the attacked state when the rescue action is successful.

### 3. Multi-sensor threat detection

The external IR sensor is read as a digital input, while the sound sensor is sampled through ADC1. The sound-processing routine collects 32 ADC samples and calculates the peak-to-peak variation.

The firmware combines the two inputs into four threat states:

| Threat state | Condition |
|---|---|
| Safe | No IR detection and no confirmed roar |
| Approaching | IR detection only |
| Roaring | Confirmed roar only |
| Critical | IR detection and confirmed roar |

Sound detection uses separate ON and OFF thresholds, with a timing requirement before a roar is confirmed. The threat state determines the buzzer alert pattern.

### 4. Buzzer control using PWM

TIM3 Channel 3 generates PWM on the buzzer output. The firmware changes the timer period and compare value to generate different tones. Alert timing is handled using elapsed-time checks rather than long blocking delays.

The rescue countdown takes priority over normal threat alerts. Its buzzer pattern changes during the final three seconds.

### 5. Drone state and rescue countdown

During battle mode, the accelerometer Z-axis is checked for the configured upside-down condition. When the condition is met, the firmware activates the attacked state and starts a 10-second rescue countdown.

If the attacked state is not cleared before the countdown expires, the firmware declares the drone dead, turns off the LED and OLED, and enters a low-power wait loop. A successful double press clears the attacked state and resumes battle mode.

### 6. OLED, LED and UART feedback

The OLED communicates over I²C1 and displays the operating mode, laser energy, shot notification and attacked-state status. LED2 indicates the current state through different patterns.

USART1 provides textual sensor telemetry, threshold-violation messages and gameplay status updates at **115200 baud, 8-N-1**.

## Hardware

The project targets the **B-L4S5I-IOT01A Discovery Board** with an STM32L4S5VITx Arm Cortex-M4 microcontroller.

### Main connections

| Component | Board connection | Function |
|---|---|---|
| USER pushbutton | PC13 | EXTI input |
| HTS221 data-ready | PD15 | EXTI input |
| OLED display | PB8 / PB9 | I²C1 |
| USART1 | PB6 (TX), PB7 (RX) | UART telemetry |
| LED2 | PB14 | Status indication |
| IR sensor | A0 / PC5 | Digital input |
| Sound sensor | A1 / PC4 | ADC1 Channel 13 |
| Buzzer | D3 / PB0 | TIM3 Channel 3 PWM |

For detailed wiring notes and interface information, see the [Hardware Setup Guide](docs/HARDWARE_SETUP.md).

## Repository structure

```text
Core/
  Inc/                    Application and interrupt-handler headers
  Src/                    Main loop and application modules
  Startup/                STM32 startup code
Drivers/
  BSP/                    B-L4S5I-IOT01 board-support drivers
  CMSIS/                  CMSIS headers and system support
  STM32L4xx_HAL_Driver/    STM32 HAL drivers
docs/
  images/                 Demonstration image and flowchart
  BUILDING.md             STM32CubeIDE build instructions
  FUNCTIONAL_OVERVIEW.md  Operating modes and functional behaviour
  HARDWARE_SETUP.md       Pin assignments and wiring notes
```

### Application modules

| File | Responsibility |
|---|---|
| `Core/Src/main.c` | Initialisation and main application loop; coordinates modes and modules |
| `Core/Src/allsensors.c` | Onboard sensor acquisition, HTS221 interrupt-driven reads, calibration and UART telemetry |
| `Core/Src/userpushbutton.c` | USER-button interrupt handling, debounce and single/double-press detection |
| `Core/Src/dronestate.c` | Upside-down detection, attacked state and rescue countdown |
| `Core/Src/zombie.c` | IR and sound sensing, threat classification and buzzer PWM |
| `Core/Src/lasergun.c` | Laser energy charging and firing |
| `Core/Src/ledblink.c` | LED status patterns |
| `Core/Src/oled.c` | OLED initialisation and status display |
| `Core/Src/stm32l4xx_it.c` | Cortex-M interrupt and exception handlers |

For a concise description of the operating logic, see the [Functional Overview](docs/FUNCTIONAL_OVERVIEW.md).

## Build and run

### Requirements

- STM32CubeIDE with an STM32L4-compatible toolchain
- B-L4S5I-IOT01A Discovery Board
- ST-LINK connection
- External IR sensor, sound sensor, buzzer and OLED display wired according to the [Hardware Setup Guide](docs/HARDWARE_SETUP.md)

### Import into STM32CubeIDE

1. Clone or download this repository.
2. Open STM32CubeIDE.
3. Select **File → Import → General → Existing Projects into Workspace**.
4. Select the repository root folder containing `.project` and `.cproject`.
5. Import the `Assignment2` project.
6. Connect the Discovery Board through ST-LINK.
7. Select the appropriate Debug or Release configuration and build the project.
8. Launch the debugger to flash and run the firmware.

To view UART output, open a serial terminal connected to the board's USART1 virtual COM port and configure it to **115200 baud, 8 data bits, no parity, 1 stop bit (8-N-1)**.

More detailed notes are available in [docs/BUILDING.md](docs/BUILDING.md).

> **CubeMX note:** An `.ioc` file is not included in this repository. The supplied `.project` and `.cproject` metadata support importing the existing STM32CubeIDE project, but graphical CubeMX reconfiguration and code regeneration may require the original `.ioc` file.

## My contributions

This was a collaborative course project. My main implementation contributions included:

- Integrated the IR sensor, sound sensor and buzzer functionality into the drone system.
- Developed the multi-sensor threat-detection logic, combining IR detection and sound analysis to classify threats into prioritised levels.
- Implemented interrupt-driven HTS221 acquisition using the data-ready EXTI signal and non-blocking I²C callbacks.
- Improved HTS221 measurement efficiency by loading factory calibration coefficients once during initialisation and reusing them for subsequent temperature and humidity conversions.

The overall firmware was jointly developed and integrated by the contributors listed below.

## Challenges and learning

A key engineering challenge was coordinating sensor acquisition and application behaviour across multiple peripherals. In particular, moving the HTS221 read path from polling to interrupt-driven I²C required handling asynchronous completion and error states without assuming that data was immediately available.

The project provided practical experience with:

- STM32 GPIO external interrupts and callback-based event handling
- I²C communication and non-blocking peripheral transactions
- ADC sampling and threshold-based signal processing
- Timer configuration and PWM signal generation
- Modular embedded C design and integration across hardware modules
- Debugging interactions between sensors, interrupts and the main application loop

## Contributors

Developed collaboratively as part of **NUS EE2028 – Microcontroller Programming and Interfacing**.

| Contributor | GitHub |
|---|---|
| Tan Shi Hui | [@shhhihuitan](https://github.com/shhhihuitan) |
| Cindy Su Myat Tun | [@sunammii](https://github.com/sunammii) |

## Acknowledgements

This project uses STM32 HAL, CMSIS and ST board-support drivers. Retain the original copyright and licence notices included with third-party files under `Drivers/`.

