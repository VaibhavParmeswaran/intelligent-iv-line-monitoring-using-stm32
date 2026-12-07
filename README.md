# Intelligent IV Line Monitoring and Automatic Safety System Using STM32

An embedded-system prototype for monitoring an intravenous (IV) drip, detecting low-fluid or no-drop conditions, and providing an automatic tube-clamping response. The system also sends live status information to an ESP8266-based web dashboard accessible on the local Wi-Fi network.

> **Important:** This repository documents an academic bench-level prototype. It is not a certified medical device, infusion pump, or substitute for clinical supervision. Do not connect it to a patient or use it for clinical decisions.

## Project overview

The project uses an STM32 microcontroller as the main controller. An IR emitter-receiver pair detects drops in the drip chamber, while a second IR sensor checks the fluid level. The STM32 calculates the drip rate and evaluates the sensor readings.

If a no-drop or low-fluid condition persists, the controller enters an alert state and then commands an SG90 servo to operate a mechanical pinch clamp. The STM32 also transmits status data to an ESP8266 over UART. The ESP8266 hosts a simple web page showing the drip rate, fluid level, and controller state.

The safety decisions and clamp control are handled by the STM32; Wi-Fi is used only for remote status viewing.

## Main features

- IR-based drip detection.
- Drip-rate calculation in drops per minute.
- Separate IR fluid-level sensing.
- Three operating states: `MONITOR`, `ALERT`, and `CLAMPED` (with an initialization state).
- Servo-driven mechanical pinch-clamp control.
- UART communication between STM32 and ESP8266.
- ESP8266-hosted mobile web dashboard.
- Local-network access through the mDNS name `ivmonitor.local`.
- No cloud service required.

## Hardware components

| Component | Purpose |
|---|---|
| STM32F103-class microcontroller | Main sensing and control unit |
| IR LED and receiver | Detect drops in the drip chamber |
| IR level sensor | Detect fluid-present / low-fluid condition |
| SG90 servo motor | Operate the mechanical pinch clamp |
| ESP8266 (NodeMCU / ESP-01) | Wi-Fi connectivity and web server |
| Regulated 5 V and 3.3 V supplies | Power the modules |
| ST-Link V2 | STM32 programming and debugging |

## Software and tools

- STM32CubeIDE / STM32CubeMX
- Embedded C
- STM32 HAL drivers
- Arduino IDE with ESP8266 board support
- ESP8266WiFi
- ESP8266WebServer
- ESP8266mDNS

## System architecture

```text
IR drip sensor ---------\
                         \
IR fluid-level sensor ---> STM32 ---> SG90 servo + pinch clamp
                         /
Optional keys ----------/

STM32 -- UART --> ESP8266 -- Wi-Fi --> Phone browser
                              |
                         Web dashboard
```

## STM32 pin assignment

The following assignment is the proposed mapping described in the project report. Confirm the exact board, module output levels, and timer configuration before wiring.

| STM32 pin | Connection | Configuration |
|---|---|---|
| PA0 | Drip IR receiver output | EXTI0, falling edge |
| PA1 | Fluid-level sensor output | GPIO input |
| PA6 | SG90 servo signal | TIM3_CH1 PWM, 50 Hz |
| PA9 / PA10 | ESP8266 RX / TX (cross-connected) | USART1, 115200 baud |
| PB12–PB15 | Optional keys | Input pull-up |

**Electrical note:** The STM32 and ESP8266 use 3.3 V logic. Do not apply 5 V to ESP8266 pins. Use a suitable regulated supply for the ESP8266 and servo, and connect grounds together. Check the STM32 board's pin tolerance and the sensor module's output voltage before connecting anything.

## Working principle

1. The IR pair detects falling drops in the drip chamber.
2. The STM32 captures drop events using an external interrupt and calculates the rate from the interval between drops.
3. The fluid-level sensor provides a second input for identifying a low-fluid condition.
4. A no-drop timeout or low-level reading moves the controller into `ALERT`.
5. If the condition persists for the configured delay, the STM32 commands the servo to close the pinch clamp and enters `CLAMPED`.
6. The STM32 sends a status line to the ESP8266 once per second.
7. The ESP8266 updates the mobile web page with the latest drip rate, fluid level, and state.

## UART data format

The STM32 sends one line per second in this format:

```text
$IV,<rate>,<level>,<state>
```

- `rate`: calculated drip rate in drops per minute.
- `level`: `1` means fluid present / OK; `0` means LOW.
- `state`: `0` = INIT, `1` = MONITOR, `2` = ALERT, `3` = CLAMPED.

The ESP8266 parses this line and makes the latest values available through its `/data` JSON endpoint.

## Repository structure

```text
iv-line-monitoring/
├── README.md
├── iv_monitor.c
└── iv_monitor.ino
```

## Setup

### 1. STM32 firmware

1. Create or open an STM32CubeIDE project for the target STM32F103-class board.
2. Configure GPIO inputs for the drip and level sensors.
3. Configure PA0 for the required external interrupt.
4. Configure TIM3_CH1 for 50 Hz PWM output on PA6.
5. Configure USART1 for 115200 baud, 8 data bits, no parity, and 1 stop bit (8N1).
6. Add `iv_monitor.c` to the application.
7. Provide the board-specific definitions and handles referenced by the file through the CubeMX-generated project (including `DROP_Pin`, `LEVEL_Pin`, `htim3`, and `huart1`).
8. Call `app_init()` after peripheral initialization, then call `app_step()` repeatedly from the main loop.

### 2. ESP8266 firmware

1. Install ESP8266 board support in the Arduino IDE.
2. Open `iv_monitor.ino`.
3. Replace `YOUR_WIFI` and `YOUR_PASSWORD` with the credentials for your local Wi-Fi network.
4. Select the correct ESP8266 board and serial port, then upload the sketch.
5. Connect the ESP8266 UART to the STM32 USART1 with TX/RX crossed and a common ground.
6. Connect a phone to the same Wi-Fi network and open `http://ivmonitor.local` if the network and phone support mDNS.

## Important configuration notes

- The servo open and close pulse widths are starting values and must be calibrated for the actual mechanical clamp.
- The fluid-level sensor's active logic level may need to be adjusted in `fluid_present()`.
- The debounce interval, no-drop timeout, and alert-to-clamp delay are firmware parameters; validate them on the bench.
- The ESP8266 requires a stable 3.3 V supply capable of handling Wi-Fi current peaks.
- The servo should use a suitable 5 V supply; do not power it from an inadequate MCU regulator.
- The mDNS name may not resolve on every network. An IP-address fallback may be needed.

## Limitations and validation status

The project report describes a prototype and planned validation procedures. It does not establish clinical performance or certification. Drip-count accuracy, false-alarm behaviour, clamp closure, release behaviour, and communication recovery must be tested and measured on the actual hardware before any performance claims are made.

Known design limitations include:
- No local display, LED, or buzzer.
- The mobile page must be open on a device connected to the same local network.
- IR sensing can be affected by bubbles, ambient light, and sensor alignment.
- The level sensor provides a digital OK/LOW indication rather than a continuous fluid measurement.
- Servo force and clamp mechanics depend on the tube and physical construction.
- The system is not a certified medical device or an infusion pump.

## Future enhancements

- Add a local LED, buzzer, or display for bedside indication.
- Add push notifications or GSM-based alerts.
- Add a load cell or analog level sensor for continuous fluid-level estimation.
- Add data logging and authentication to the web interface.
- Evaluate battery backup, enclosure design, reliability, and clinical safety requirements.

## Contributors

- Hamsanand D
- Vaibhav P
- Sri Balaji S

## Academic context

Course: **21ECC301P – Microprocessor, Microcontroller and Interfacing Techniques**  
Department: **Electronics and Communication Engineering**  
Institution: **SRM Institute of Science and Technology**

---

This repository is based on the team's academic project report, *Intelligent IV Line Monitoring and Automatic Safety System Using STM32* (November 2026).
