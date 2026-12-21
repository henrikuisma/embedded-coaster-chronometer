# Embedded Coaster Chronometer

*Centisecond-resolution hydration telemetry for rigorously unscientific benchmarks.*

<p align="center">
  <img src="docs/coaster-demo.jpg" alt="Embedded Coaster Chronometer armed at 00:00:00 beneath a glass of water" width="420" />
</p>

Embedded Coaster Chronometer is a bare-metal timing instrument disguised as an ordinary coaster. Place a beverage container on the coaster to arm and zero the timer, lift it to begin measurement, and set it back down to freeze the elapsed time on the OLED display—persisting long enough for peer review and independent witness verification.

Built out of pure academic curiosity to measure container-to-coaster turnaround time, fluid-transfer throughput, and the statistically significant effect of an encouraging audience on hydration efficiency. Optimized for standard 330 ml cylindrical test vessels, though compatible with most desktop labware.

> [!CAUTION]
> **Disclaimer:** Intended strictly for water, sparkling beverages, and other responsible hydration protocols. The author endorses neither haste nor poor life choices—only accurate instrumentation.

## Engineering Highlights

Written in **pure bare-metal C11** for the ATmega328P (`avr-gcc` / `avr-libc`) with **zero Arduino framework** and **zero third-party runtime libraries**:

- **Direct register-level peripheral drivers:**
  - **Timer1 CTC systick** (`src/drivers/systick.c`): exact 1 ms hardware tick ISR with `ATOMIC_BLOCK` 32-bit readout
  - **10-bit SAR ADC** (`src/drivers/adc.c`): `ADMUX`/`ADCSRA`/`DIDR0` configuration at 125 kHz ADC clock with 4× oversampling
  - **Hardware TWI (I2C) @ 400 kHz** (`src/drivers/twi.c`): direct `TWCR`/`TWDR`/`TWSR` master driver with bus-hang timeout guard
  - **Zero-framebuffer SSD1306 OLED driver** (`src/drivers/ssd1306.c`): streams 2×-scaled `PROGMEM` glyphs directly into GDDRAM pages—0 bytes of SRAM framebuffer and 0 heap allocations
  - **USART0 telemetry** (`src/drivers/uart.c`): 9600 8N1 calibration logger using `PROGMEM` strings (`PSTR`) without `stdio`/`printf` bloat
- **Power management:** disables the unused Analog Comparator (`ACSR`), clock-gates unused peripherals via `PRR`, and sleeps the CPU in `SLEEP_MODE_IDLE` between 1 ms Timer1 ticks
- **Deterministic signal processing & FSM** (`lib/chronometer/`): fixed-point Q12.4 EMA filter, startup auto-tare with bounded idle zero-drift tracking, Schmitt-trigger hysteresis, and edge-timestamped debouncing (zero float math, zero dynamic memory)
- **Host unit tests & CI:** hardware-independent core tested natively via `pio test -e native` (Unity) and verified on every push with GitHub Actions

## How It Works

The measurement cycle is modeled as a deterministic 4-state finite state machine in [`lib/chronometer/chronometer.c`](lib/chronometer/chronometer.c):

1. **Place container** → timer resets to `00:00:00` and arms.
2. **Lift container** → live timing starts immediately.
3. **Return container** → timer freezes on the recorded duration.
4. **Lift container again** → previous result stays visible until the next test vessel is placed on the coaster.

| State | Container on coaster | Display | Transition trigger | Next state |
| --- | --- | --- | --- | --- |
| `CHRONO_STATE_FINISHED_LIFTED` *(boot)* | No | Previous final time kept visible (`00:00:00` on boot) | New container placed | `CHRONO_STATE_RESET_ZERO` *(resets to `00:00:00`)* |
| `CHRONO_STATE_RESET_ZERO` | Yes | `00:00:00` | Container lifted | `CHRONO_STATE_RUNNING` |
| `CHRONO_STATE_RUNNING` | No | Live elapsed time | Container placed | `CHRONO_STATE_FINISHED_SHOW` |
| `CHRONO_STATE_FINISHED_SHOW` | Yes | Frozen final time (e.g. `01:33:70`) | Container lifted | `CHRONO_STATE_FINISHED_LIFTED` *(time stays visible)* |

## Hardware

| Component | Details | Notes |
| --- | --- | --- |
| Microcontroller & Display | Arduino Nano V3 (ATmega328P, USB-C) with integrated 0.91" SSD1306 OLED (128×32) | `board = nanoatmega328new`; OLED connected internally via I2C (`0x3C`) |
| Force sensor | RFP602 flexible thin-film resistive pressure sensor (0–1 kg) | Detects container presence beneath the coaster surface |
| Sensor breakout module | FSR402 / RFP602 voltage conversion & comparator module | Analog output (`AO`) wired to `A0`; digital output (`DO`) unused |
| Power supply | Enclosed 2×CR2032 coin cell holder with ON/OFF switch | 6 V nominal (2×3 V in series) |
| Enclosure | Any coaster of your choice (e.g., solid wood or 3D-printed housing) | Prototype uses a square solid walnut coaster (9 × 9 × 1 cm), milled internally to house the electronics |

## Wiring

The 0.91" OLED is built directly onto the Arduino Nano board (internal I2C on `A4` SDA / `A5` SCL, address `0x3C`), so only the force sensor chain and battery holder require external wiring.

![Wiring Schematic](docs/wiring-diagram.svg)

| Signal | From | To (Arduino Nano) | Notes |
| --- | --- | --- | --- |
| Pressure sensor | `R1` RFP602 (`1`, `2`) | `U2` Breakout `IN1`, `IN2` | Non-polarized resistive film |
| Sensor VCC | `U2` Breakout `VCC` (pin 3) | `+5V` (pin 27) | Powers voltage divider and op-amp/comparator |
| Sensor GND | `U2` Breakout `GND` (pin 4) | `GND` (pin 4 / common ground) | Common ground |
| Sensor analog out | `U2` Breakout `AO` (pin 6) | `A0` (pin 19) | Analog input (`ADC0`); `DO` left unconnected (NC) |
| Battery `+` (switched) | `BT1` 2×CR2032 (`+`) via `SW1` | `VIN` (pin 30) | 6 V nominal via integrated ON/OFF switch |
| Battery `-` | `BT1` 2×CR2032 (`-`) | `GND` (pin 29) | Common ground |

## Build, Test, and Flash

The firmware has no framework dependencies and can be compiled directly with `avr-gcc` / `avr-libc` and flashed with `avrdude`. [PlatformIO](https://platformio.org/) is used for convenience to manage the AVR toolchain, upload, serial monitor, and native Unity tests—either via the **PlatformIO IDE** extension for VS Code (open the project folder and use the Build, Upload, Monitor, and Test actions in the status bar / sidebar) or via the PlatformIO CLI:

```bash
pio test -e native   # Run host C11 unit tests (Unity)
pio run              # Build bare-metal ATmega328P firmware (-Wall -Wextra -Wshadow -Werror)
pio run -t upload    # Flash to Arduino Nano
pio device monitor   # Open serial monitor (9600 baud) for sensor calibration
```

If `pio` is not in your `PATH`, the CLI executable is typically located at `~/.platformio/penv/bin/pio`.

## Calibration

All thresholds and hardware options live in [`include/config.h`](include/config.h):

- With `ENABLE_UART_DEBUG 1`, `pio device monitor` (9600 baud) streams live `raw`, `filt`, `base`, `delta`, `down`, and `state` telemetry.
- Place an empty and full container on the coaster to verify `SENSOR_RISES_ON_LOAD` and tune `SENSOR_PLACE_THRESHOLD` / `SENSOR_LIFT_THRESHOLD`.
- Change `DISPLAY_ROTATE_180` (`1` or `0`) to match your physical mounting orientation.
- Set `ENABLE_UART_DEBUG 0` for the final build to clock-gate USART0 via `PRR`.

## Project Structure

```text
.
├── .github/workflows/
│   └── ci.yml                  # Native unit tests + AVR cross-compile CI
├── docs/
│   ├── coaster-demo.jpg        # Finished walnut coaster prototype
│   └── wiring-diagram.svg      # Pin-level wiring schematic
├── include/
│   └── config.h                # Hardware, timing, and calibration parameters
├── lib/chronometer/
│   ├── chronometer.h           # Hardware-independent C11 DSP & FSM API
│   └── chronometer.c           # Fixed-point EMA, hysteresis, debounce, MM:SS:CC
├── src/
│   ├── main.c                  # Entry point, PRR/IDLE power management, superloop
│   └── drivers/
│       ├── adc.{h,c}           # Register-level 10-bit SAR ADC driver
│       ├── ssd1306.{h,c}       # Zero-framebuffer 128×32 OLED driver + PROGMEM font
│       ├── systick.{h,c}       # Timer1 CTC 1 ms ISR + atomic millis()
│       ├── twi.{h,c}           # 400 kHz hardware TWI/I2C master with timeout
│       └── uart.{h,c}          # Bare-metal USART0 TX telemetry driver
├── test/test_chronometer/
│   └── test_chronometer.c      # Unity host unit test suite
├── platformio.ini
└── README.md
```
