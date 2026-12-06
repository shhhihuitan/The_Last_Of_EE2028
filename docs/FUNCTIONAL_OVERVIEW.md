# Functional overview

## Operating modes

The application defines `STANDBY_MODE` and `BATTLE_MODE` in `main.c`. The USER button's double-press event changes modes. A double press while the drone is attacked clears the attacked state and resumes battle mode; otherwise, it returns to standby.

A single-press event is passed to the laser-gun module. In battle mode, and while the drone is not attacked, the module increases energy and fires when its energy threshold is met.

## Sensor and telemetry path

`allsensors.c` initialises the board-support drivers for the accelerometer, magnetometer, gyroscope, pressure sensor, and HTS221. The HTS221 provides temperature and humidity; its data-ready signal is configured as an EXTI source and its I²C read uses the interrupt-driven HAL path. Sensor telemetry and threshold reporting are also implemented in this module and sent over USART1.

## Drone and threat state

In battle mode, `dronestate.c` uses the accelerometer Z reading to detect the configured upside-down condition. The attacked state starts the rescue countdown and coordinates with `zombie.c`, which samples an IR input and an analogue sound input and drives the buzzer through timer PWM.

## User feedback

`oled.c` updates the OLED status over I²C. `ledblink.c` controls the onboard LED: steady on in standby, 1 Hz blinking in battle mode, and 2 Hz blinking while attacked. UART1 provides textual startup, mode, sensor, and game-state messages.
