# The Last Of EE2028

An interactive drone-survival system developed for **NUS EE2028 – Microcontroller Programming and Interfacing**. The firmware runs on the **B-L4S5I-IOT01A** discovery board, based on the **STM32L4S5VITx / Cortex-M4** microcontroller.

The project combines sensor acquisition, interrupt-driven input handling, UART telemetry, an OLED status display, and a small state-based gameplay loop.

## Project highlights

- **Sensor monitoring:** accelerometer, magnetometer, gyroscope, pressure, and HTS221 temperature/humidity readings.
- **Interrupt-driven acquisition:** the HTS221 data-ready signal triggers an EXTI interrupt; its temperature/humidity data is retrieved using non-blocking I²C callbacks.
- **User controls:** the USER pushbutton supports single- and double-press actions.
- **Drone state:** in battle mode, an upside-down orientation (based on accelerometer Z) triggers the attacked state and rescue countdown.
- **Threat detection:** an IR input and an analogue sound sensor are used for zombie/threat detection; a timer-driven PWM output controls the buzzer.
- **Laser-gun mechanic:** button actions charge energy and fire when the energy threshold is reached.
- **Status feedback:** UART1 prints telemetry and state messages; the OLED displays the current mode and game status; an LED indicates the current state.

## Technical Implementation

The system was implemented using modular C programming and STM32 HAL libraries, with hardware peripherals and interrupt-driven processes coordinating the gameplay logic.

### 1. Interrupt-Driven Sensor Acquisition (I²C)

- Configured the HTS221 temperature and humidity sensor to generate a Data Ready interrupt.
- Used GPIO EXTI15 to detect when new sensor measurements are available.
- Implemented non-blocking I²C memory reads using `HAL_I2C_Mem_Read_IT()`.
- Used HAL I²C completion and error callbacks to handle asynchronous data transfers.
- Applied factory calibration values to convert raw sensor readings into temperature and humidity measurements.

### 2. GPIO External Interrupts (EXTI)

- Implemented interrupt-driven USER pushbutton detection.
- Used debouncing and timing logic to distinguish between single and double presses.
- Double presses control transitions between standby and battle modes, while single presses activate the laser-gun charging mechanism.

### 3. Sensor Processing and UART Telemetry

- Integrated onboard accelerometer, magnetometer, gyroscope, pressure and HTS221 sensors using ST board-support drivers.
- Defined threshold ranges for sensor measurements.
- Used USART1 to transmit sensor readings, threshold violations and gameplay status messages.
- Configured serial communication at 115200 baud, 8-N-1.

### 4. ADC-Based Threat Detection and PWM

- Used ADC1 to acquire analogue sound sensor readings.
- Collected multiple ADC samples and evaluated signal variation for sound detection.
- Combined analogue sound detection with digital IR sensor input to determine zombie threat levels.
- Used TIM3 PWM output to generate different buzzer alert frequencies.

### 5. State-Based Gameplay Logic

- Implemented standby and battle operating modes.
- Used accelerometer Z-axis readings to detect an upside-down drone orientation.
- Triggered an attacked state and rescue countdown when the configured condition was detected.
- Implemented laser energy charging and firing mechanics based on user button interactions.

### 6. OLED and LED Status Feedback

- Developed a custom OLED interface using I²C communication.
- Displayed the current operating mode, laser energy and gameplay status.
- Used LED blinking patterns to indicate standby, battle and attacked states.

For further details, see the [Functional Overview](docs/FUNCTIONAL_OVERVIEW.md).

## System Architecture

The firmware follows a modular structure, separating sensor acquisition, user input handling, drone state management and user feedback into individual C modules.

### Drone State Flowchart

The following flowchart illustrates the drone's state transitions and associated rescue logic.

[View Drone State Flowchart (PDF)](docs/images/drone_flowchart-The_Last_Of_EE2028.pdf)

For further details, see the [Functional Overview](docs/FUNCTIONAL_OVERVIEW.md).

## Project Demonstration

![Project Demonstration](docs/images/demo_thumbnail.jpg)

[▶ Watch the full project demonstration (3 min 27 sec)](https://drive.google.com/file/d/1BJL551e-qX33L6ogTNOUG4cHyMABF9HH/view)

*Video hosted on Google Drive.*

## Hardware and software

| Item | Details |
|---|---|
| Development board | B-L4S5I-IOT01A |
| MCU | STM32L4S5VITx (Arm Cortex-M4) |
| IDE | STM32CubeIDE (project metadata targets STM32CubeIDE 1.19-era tooling) |
| Language | C, with the STM32 startup assembly file |
| Firmware framework | STM32 HAL, CMSIS, and ST board-support drivers included in `Drivers/` |
| Serial output | USART1, 115200 baud, 8 data bits, no parity, 1 stop bit |

The project uses the board's onboard sensors and peripherals, together with the external Grove-style IR and sound inputs described in the source comments. Check the pin assignments in `Core/Src/` and the board documentation before wiring external modules.

### Hardware Setup

For board pin assignments, external sensor connections and peripheral configurations, refer to the [Hardware Setup Guide](docs/HARDWARE_SETUP.md).

## Source layout

```text
Core/
  Inc/       Application and interrupt-handler headers
  Src/       Main loop, sensor handling, state logic, UI and callbacks
  Startup/   STM32L4S5VITx startup assembly
Drivers/
  BSP/       B-L4S5I-IOT01 board support and component drivers
  CMSIS/     Arm/ST CMSIS headers and system support
  STM32L4xx_HAL_Driver/  STM32 HAL implementation and headers
docs/        Project notes and build guidance
*.ld         Flash and RAM linker scripts
.project     Eclipse/STM32CubeIDE project metadata
.cproject    Eclipse managed-build configuration
```

### Application modules

| File | Responsibility |
|---|---|
| `Core/Src/main.c` | Initialises peripherals/modules and coordinates the main application loop and operating modes. |
| `Core/Src/allsensors.c` | Sensor initialisation/readings, HTS221 interrupt-driven acquisition, and UART telemetry/threshold reporting. |
| `Core/Src/userpushbutton.c` | USER-button interrupt callback, debouncing, and single/double-press detection. |
| `Core/Src/dronestate.c` | Drone attacked/dead state, rescue countdown processing, and low-power wait behaviour. |
| `Core/Src/zombie.c` | IR and sound detection, threat state, buzzer PWM, and rescue countdown support. |
| `Core/Src/lasergun.c` | Laser energy charging and firing state. |
| `Core/Src/ledblink.c` | LED indication for standby, battle, and attacked states. |
| `Core/Src/oled.c` | OLED initialisation, drawing, and status display over I²C. |
| `Core/Src/stm32l4xx_it.c` | Cortex-M interrupt and exception handlers. |
| `Core/Src/stm32l4xx_hal_msp.c` | HAL low-level peripheral support and MSP configuration. |

Telemetry functions are implemented in `allsensors.c`; there is no separate `telemetry.c` in the supplied source archive.

## Build and run

1. Install STM32CubeIDE and the STM32 toolchain supported by your course/project setup.
2. Extract this repository into a folder accessible to STM32CubeIDE.
3. In STM32CubeIDE, choose **File → Import → General → Existing Projects into Workspace**.
4. Select the extracted repository root (the folder containing `.project` and `.cproject`) and import the `Assignment2` project.
5. Connect the B-L4S5I-IOT01A board using its ST-LINK interface.
6. Build the project, then select the matching debug configuration and launch it on the board.
7. To view serial messages, connect a terminal to the board's USART1 virtual COM port at **115200 baud, 8-N-1**.

The active OpenOCD configuration referenced by `Assignment2.launch` is `Assignment2.cfg`. Debugger behaviour can depend on the installed STM32CubeIDE/OpenOCD/ST-LINK versions.

## Important project-file note

The supplied ZIP contains the STM32CubeIDE `.project` and `.cproject` files, linker scripts, startup code, source files, and vendor drivers. It **does not contain an `.ioc` file**. The existing project can still be imported using its Eclipse/STM32CubeIDE metadata, but CubeMX graphical re-generation of the peripheral configuration may not be available without the original `.ioc` file.

The generated `Debug/` and `Release/` build outputs are intentionally excluded from version control. Build them locally in STM32CubeIDE instead.

## Credits and third-party components

This was developed as a collaborative EE2028 course project. Please retain the original ST/CMSIS/HAL/BSP copyright and licence notices in the vendor files under `Drivers/`. A repository-level open-source licence has not been added; confirm contributor ownership and course requirements before choosing one.

## Contributors

Developed collaboratively as part of **NUS EE2028 – Microcontroller Programming and Interfacing**.

| Contributor | GitHub |
|---|---|
| Tan Shi Hui | [@shhhihuitan](https://github.com/shhhihuitan) |
| Cindy Su Myat Tun | [@sunammii](https://github.com/sunammii) |

This project was jointly designed, developed and integrated by both contributors as part of NUS EE2028.
