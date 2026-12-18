# Galvo Fiber Laser Autofocus & Z-Axis Controller

An ESP32-based motorized Z-axis and autofocus control system engineered for Galvo fiber laser engravers. Designed for repeatable focal positioning across multiple F-Theta lenses, variable material thicknesses, stainless steel color defocus offsets, timed 3D deep relief engraving passes, and isolated LightBurn pedal triggering.

---

## Features

- **Multi-Board PlatformIO Environments:** Pre-configured build targets for both standard **38-pin ESP32 WROOM DA DevKits** (default) and the **WeAct Studio CAN485 DevBoard V1**, selectable directly from the VS Code / PlatformIO environment switcher.
- **Multi-Driver Motor Architecture:** Compile-time switching (`#define ACTIVE_MOTOR`) between **RS485**, standard **STEP/DIR (ESD)**, and a **Dummy** simulation driver for offline UI testing without hardware.
- **Hardware Direction Jumpers (`DIR` & `HM_DIR`):** Two 2-pin jumper headers allow inverting motor travel direction (`PIN_JMP_DIR`) and homing direction (`PIN_JMP_HM_DIR`) independently in hardware without modifying firmware—supported across both `RS485` and `ESD` (Step/Dir) motor drivers.
- **Closed-Loop MKS SERVO57D Support & Stall Recovery:** Native binary protocol implementation for MKS SERVO57D closed-loop stepper motors over RS485 (`0xFD` relative move with completion feedback, `0x31` 48-bit accumulated encoder readout, `0x3E` live stall polling, `0x3D` automatic protection release, `0x90` home/limit configuration, `0x91` native Go Home, `0xF3` enable, `0xF7` emergency stop, and `0x80` magnetic encoder calibration).
- **One-Click RS485 Motor Configuration:** Built-in `Configure Motor` routine (also executed automatically at the start of the Setup Wizard) writes `SR_vFOC` work mode (`0x82`), `1600 mA` working current (`0x83`), `16` microsteps (`0x84`), `EN=Hold` (`0x85`), locked-rotor protection (`0x88`), and homing/end-limit parameters (`0x90`) directly to the MKS SERVO57D over RS485, displays a 4-line OLED summary, and runs automatic Z-axis homing.
- **Quick-Step Toggle Switches & 0.01 mm Fine Precision:** Two momentary `(ON)-OFF-(ON)` center-off spring-return toggle switches (**±10 mm** and **±100 mm**) allow rapid, intuitive entry of large heights and focal distances, while the EC11 rotary encoder provides **0.01 mm** fine adjustment with velocity-sensitive acceleration.
- **Live Main Menu Status Bar:** Displays the active lens shorthand (`L70`–`L300`), current Z-axis height (`Z`), workpiece material thickness (`M`), and active steel color offset (`C1`–`C4`, when enabled) on a single compact header line (e.g., `L70 Z200.00 M12.50 C1`).
- **Persistent Z-Axis Position (NVRAM + Encoder Sync):** Automatically saves the current Z-height in ESP32 NVRAM (`lastZ`) whenever motion completes, restores it across full power cycles, and anchors the MKS SERVO57D 48-bit encoder baseline at boot.
- **Isolated LightBurn Pedal & Auto-Start Trigger:** Non-blocking software-debounced push-button pedal input (`PIN_PEDAL_BTN`) and galvanically isolated relay trigger output (`PIN_LASER_RELAY`) for manual LightBurn triggering and single-shot automatic start during 3D engraving runs.
- **Dual-Mode Precision Homing:**
  - **RS485 Mode:** Uses the MKS SERVO57D's built-in `0x91` Go Home sequence with the top limit switch wired directly to the motor's opto-isolated `IN_1` input, with live stall detection and automatic recovery.
  - **ESD Step/Dir Mode:** Two-stage precision homing (high-speed approach, back-off, and low-speed latch) using `PIN_LIMIT_TOP` (`GPIO 27`).
- **Multi-Lens Management & Bitmask Filtering:** Supports up to 6 F-Theta lenses (`70x70`, `110x110`, `150x150`, `200x200`, `220x220`, `300x300`). Users select their installed lenses during the Setup Wizard, dynamically filtering selection and calibration menus.
- **Automatic Focus Calculation:** Real-time calculation of target Z-height with built-in physical crash protection:
  $$Z_{\text{target}} = H_{\text{material}} + F_{\text{lens}} + \Delta Z_{\text{color}}$$
- **Stainless Steel Color Offsets:** Four configurable defocus presets (`C1`–`C4`) plus `Off` for repeatable color marking on stainless steel.
- **2.5D / 3D Deep Engraving Modes:**
  - **Manual Jog:** Real-time Z-axis stepping (`0.01 mm` resolution) with velocity-sensitive rotary encoder acceleration.
  - **Timed Auto-Descent with Pedal Start & 5s Dual-Minus Abort:** Set total job duration (`HH:MM:SS`) and total Z-depth (`0.01 mm` precision). On the `READY!` screen, press the **Pedal / Relay button** to trigger LightBurn via a single relay pulse and start the run (or click the **Encoder button** to exit). During execution, the Z-axis linearly descends throughout the run and automatically retracts to the starting focal plane upon completion—or when both **`-10 mm`** and **`-100 mm`** switches are held down together for **5 seconds** (with an on-screen countdown).
- **In-Menu Motor Calibration:** Built-in encoder calibration routine (`0x80`) for MKS SERVO57D (available when compiled for RS485), protected by a `YES/NO` confirmation prompt and followed by automatic Z-axis homing.
- **Persistent NVRAM Storage:** All lens focal lengths, active lens masks, color offsets, material height, last known Z-position, and calibration states are saved automatically to ESP32 flash via `Preferences`.

---

## Supported Controller Boards

1. **ESP32 WROOM DA DevKit (38-pin — Default):** Primary controller board paired with an external RS485 transceiver or Step/Dir (ESD) motor driver.
2. **WeAct Studio CAN485 DevBoard V1:** Compact ESP32 controller board featuring an integrated onboard RS485 transceiver and wide-range DC input (supports `RS485` and `Dummy` motor modes).

---

## Hardware Pinouts (`Pins.h`)

The default build target is `esp32_wroom_da` (`ACTIVE_BOARD=0`). You can switch boards in the PlatformIO environment selector or by setting `ACTIVE_BOARD` in `include/Pins.h`.

### 1. ESP32 WROOM DA (`env:esp32_wroom_da` / `BOARD_WROOM_DA` — Default)

| Peripheral | Signal | ESP32 GPIO | Notes |
| :--- | :--- | :---: | :--- |
| **OLED Display (I2C)** | SDA | `GPIO 21` | Default hardware I2C Data |
| | SCL | `GPIO 22` | Default hardware I2C Clock |
| **EC11 Rotary Encoder** | Encoder A | `GPIO 32` | Hardware Interrupt (`INPUT_PULLUP`) |
| | Encoder B | `GPIO 33` | Hardware Interrupt (`INPUT_PULLUP`) |
| | Push Button | `GPIO 25` | Debounced (`INPUT_PULLUP`) |
| **Quick-Step Switch 1 (`±10 mm`)** | `+10 mm` (`PIN_BTN_PLUS10`) | `GPIO 34` | `(ON)-OFF-(ON)` center-off switch — **requires 10 kΩ pull-up to 3.3V** |
| | `-10 mm` (`PIN_BTN_MINUS10`) | `GPIO 35` | `(ON)-OFF-(ON)` center-off switch — **requires 10 kΩ pull-up to 3.3V** |
| **Quick-Step Switch 2 (`±100 mm`)** | `+100 mm` (`PIN_BTN_PLUS100`) | `GPIO 36` | (`VP`) `(ON)-OFF-(ON)` center-off switch — **requires 10 kΩ pull-up to 3.3V** |
| | `-100 mm` (`PIN_BTN_MINUS100`) | `GPIO 39` | (`VN`) `(ON)-OFF-(ON)` center-off switch — **requires 10 kΩ pull-up to 3.3V** |
| **Direction Jumpers** | Move Dir (`PIN_JMP_DIR`) | `GPIO 23` | Jumper to `GND` = invert motor travel direction (`INPUT_PULLUP`) |
| | Home Dir (`PIN_JMP_HM_DIR`) | `GPIO 19` | Jumper to `GND` = invert homing direction (`INPUT_PULLUP`) |
| **Limit Switch (ESD Mode)** | Top Endstop | `GPIO 27` | Active `LOW` (`PIN_LIMIT_TOP` — used in `ESD` mode; `RS485` mode wires switch to MKS `IN_1`) |
| **RS485 Interface** | TX (`Serial2`) | `GPIO 16` | Connects to RS485 transceiver DI/TX |
| | RX (`Serial2`) | `GPIO 17` | Connects to RS485 transceiver RO/RX |
| **Step/Dir (ESD Mode)** | Enable (`EN`) | `GPIO 14` | Active `LOW` |
| | Step (`STEP`) | `GPIO 18` | Pulse output (moved off `GPIO 12` boot-strapping pin) |
| | Direction (`DIR`) | `GPIO 13` | `HIGH` = Up, `LOW` = Down (inverted when `PIN_JMP_DIR` is jumpered to `GND`) |
| **Laser Pedal Trigger** | Pedal Button | `GPIO 4` | Software debounced (`INPUT_PULLUP`) |
| | Relay Output | `GPIO 26` | Drives isolated relay module (`COM` / `NO`, moved off `GPIO 15`) |

### 2. WeAct Studio CAN485 DevBoard V1 (`env:weact_can485_v1` / `BOARD_WEACT_CAN485`)

> **Note:** On the WeAct CAN485 V1 board, `GPIO 21`, `GPIO 22`, and `GPIO 17` are internally wired to the onboard RS485 transceiver. I2C, quick-step toggle switches, direction jumper, limit switch, pedal, and relay signals are mapped to the FPC connector pins, and `MOTOR_TYPE_ESD` is disabled on this target.

| Peripheral | Signal | ESP32 GPIO | Notes |
| :--- | :--- | :---: | :--- |
| **OLED Display (I2C)** | SDA | `GPIO 18` | FPC pin 16 (`PIN_OLED_SDA`) |
| | SCL | `GPIO 19` | FPC pin 14 (`PIN_OLED_SCL`) |
| **EC11 Rotary Encoder** | Encoder A | `GPIO 32` | FPC pin 8 (`INPUT_PULLUP`) |
| | Encoder B | `GPIO 33` | FPC pin 9 (`INPUT_PULLUP`) |
| | Push Button | `GPIO 25` | FPC pin 10 (`INPUT_PULLUP`) |
| **Quick-Step Switch 1 (`±10 mm`)** | `+10 mm` (`PIN_BTN_PLUS10`) | `GPIO 34` | FPC pin 6 — **requires external 10 kΩ pull-up to 3.3V** |
| | `-10 mm` (`PIN_BTN_MINUS10`) | `GPIO 35` | FPC pin 7 — **requires external 10 kΩ pull-up to 3.3V** |
| **Quick-Step Switch 2 (`±100 mm`)** | `+100 mm` (`PIN_BTN_PLUS100`) | `GPIO 39` | FPC pin 5 — **requires external 10 kΩ pull-up to 3.3V** |
| | `-100 mm` (`PIN_BTN_MINUS100`) | `GPIO 38` | FPC pin 4 — **requires external 10 kΩ pull-up to 3.3V** |
| **Direction Jumpers** | Move Dir (`PIN_JMP_DIR`) | `GPIO 37` | FPC pin 3 — Jumper to `GND` = invert move (**requires 10 kΩ pull-up to 3.3V**) |
| | Home Dir (`PIN_JMP_HM_DIR`) | `GPIO 13` | Unused MicroSD pin — Jumper to `GND` = invert home (`INPUT_PULLUP`; leave SD empty) |
| **Limit Switch (Fallback)** | Top Endstop | `GPIO 23` | FPC pin 13 (`PIN_LIMIT_TOP` — `RS485` mode uses MKS `IN_1`) |
| **RS485 Interface** | TX (`Serial2`) | `GPIO 22` | Wired to onboard RS485 transceiver (`DI`) |
| | RX (`Serial2`) | `GPIO 21` | Wired to onboard RS485 transceiver (`RO`) |
| | Flow Control | `GPIO 17` | Wired to onboard RS485 transceiver (`DE/RE`) |
| **Laser Pedal Trigger** | Pedal Button | `GPIO 5` | FPC pin 12 (`INPUT_PULLUP`) |
| | Relay Output | `GPIO 16` | FPC pin 15 (`COM` / `NO`) |
| **Status LED** | WS2812 RGB | `GPIO 4` | Onboard addressable LED |

> **Quick-Step Toggle Switch Wiring Note (External Pull-Up Required):**
> The four quick-step inputs (`+10`, `-10`, `+100`, `-100`) are wired using **two 3-pin momentary `(ON)-OFF-(ON)` center-off spring-return toggle switches** (one switch for `±10 mm` and one for `±100 mm`). Connect the **center common pin** of each toggle switch to **`GND`**, and connect the two outer throw pins (`+` and `-`) to their respective GPIO pins. Because `GPIO 34–39` on the ESP32 are **input-only** pins without internal pull-up resistors, each GPIO line **must** have an external **10 kΩ pull-up resistor to `3.3V`** (and an optional **100 nF capacitor to `GND`** for hardware debounce/noise filtering).

> **Direction Jumpers Wiring Note (`PIN_JMP_DIR` & `PIN_JMP_HM_DIR`):**
> Each direction jumper bridges its GPIO pin to **`GND`** when installed (`LOW` = inverted direction, open/`HIGH` = default direction). On **ESP32-WROOM-DA**, `GPIO 23` and `GPIO 19` use internal `INPUT_PULLUP` resistors and require no external pull-ups. Jumpers are read at boot and whenever **Setup -> Configure Motor** or the **Setup Wizard** runs. In **RS485 mode**, if you change the `PIN_JMP_HM_DIR` jumper, run **Setup -> Configure Motor** so the MKS SERVO57D stores the updated `0x90` homing direction (`CW`/`CCW`).

> **Hardware Safety Warning:** Always use a galvanically isolated (optocoupler) relay module between `PIN_LASER_RELAY` and the fiber laser controller's pedal input. Connect **only** the relay's dry contacts (`COM` and `NO`) to the laser controller—never share a common `GND` between the laser controller and the ESP32.

---

## Software & Motor Setup

### 1. PlatformIO Build Environments (`platformio.ini`)
This project is built with **PlatformIO** (Arduino framework for `espressif32`) and defaults to **`esp32_wroom_da`**:

```ini
[platformio]
default_envs = esp32_wroom_da

[env]
platform = espressif32
framework = arduino
monitor_speed = 115200
lib_deps =
    olikraus/U8g2

[env:esp32_wroom_da]
board = esp32dev
build_flags =
    -D ACTIVE_BOARD=0

[env:weact_can485_v1]
board = esp32dev
build_flags =
    -D ACTIVE_BOARD=1
```

In VS Code, clicking **Build** or **Upload** will automatically target **`env:esp32_wroom_da`** unless you explicitly select **`env:weact_can485_v1`** in the bottom status bar.

### 2. Selecting the Motor Driver
Open `src/main.cpp` and select your hardware interface by uncommenting the corresponding `ACTIVE_MOTOR` macro:

```cpp
#define MOTOR_TYPE_DUMMY  0
#define MOTOR_TYPE_ESD    1
#define MOTOR_TYPE_RS485  2

// #define ACTIVE_MOTOR MOTOR_TYPE_DUMMY
// #define ACTIVE_MOTOR MOTOR_TYPE_ESD
#define ACTIVE_MOTOR MOTOR_TYPE_RS485
```

### 3. MKS SERVO57D Wiring & Configuration (RS485 Mode)
Before running the Setup Wizard or `Configure Motor`, verify the basic RS485 communication parameters on your MKS SERVO57D (via its onboard OLED menu or *MKS ServoD Control*):
- **Slave ID:** `01` (`0x01`)
- **RS485 Baud Rate:** `38400` bps (`MKS_RS485_BAUD`)

*(If the motor does not respond during configuration, the OLED will display `"No Motor Reply! / Set 38400bps ID:01"`).*

#### Top & Optional Bottom Endstop Wiring on MKS SERVO57D (8+8 Screw Terminal Version)
- Set **DIP switches 2 and 3 to `ON`** on the back of the MKS SERVO57D to supply internal isolated **+5V** and **GND** directly to `EVCC` and `EGND` (do **not** connect external 24V jumpers to `EVCC` when DIP 2 & 3 are `ON`).
- Connect the top mechanical limit switch directly between **`EGND`** (`COM`) and **`IN_1`** (`NO` for `HmTrig = Low`, or `NC` for `HmTrig = High` wire-break protection).
- **Optional Bottom Hard-Limit (`IN_2`):** Because `Configure Motor` enables hardware end-limit protection (`EndLimit = Enable`), you can wire a secondary bottom safety switch (~5 mm below the lowest focal point) between **`EGND`** and **`IN_2`** using the same trigger polarity (`NO`/`NC`) as `IN_1` — the motor will automatically stop downward travel if triggered, with no extra firmware setup required.

#### Automated Motor Parameters (`Configure Motor` / Setup Wizard)
Running **Setup -> Configure Motor** (or starting the **Setup Wizard**) reads the hardware direction jumpers (`PIN_JMP_DIR` and `PIN_JMP_HM_DIR`), writes the following settings to the MKS SERVO57D over RS485, displays a 4-line summary on the OLED, and immediately runs a homing cycle:
- **Work Mode (`0x82`):** `SR_vFOC` (`0x05`, Serial closed-loop FOC mode)
- **Working Current (`0x83`):** `1600 mA` (adjustable via `MKS_DEFAULT_CURRENT_MA` in `RS485Motor.h`, max `3000 mA`)
- **Subdivision (`0x84`):** `16` microsteps (`3200` pulses/rev = `800.0` steps/mm on a `4.0` mm leadscrew)
- **Enable Pin Mode (`0x85`):** `Hold` (`0x02`, always enabled so the Z-axis stays locked without an external `EN` wire)
- **Stall / Locked-Rotor Protection (`0x88`):** `Enable` (`0x01`, cuts coil power automatically if the axis binds or hits an obstruction)
- **Home & End-Limit (`0x90`):** `HmTrig = Low`, `HmDir = CW` (or `CCW` when `PIN_JMP_HM_DIR` is jumpered to `GND`), `HmSpeed = 300 RPM`, `EndLimit = Enable`

---

## Menu Structure

### First-Boot Setup Wizard
On initial boot (or via **Setup -> Run Setup Wizard**), the controller guides you through:
1. **Motor Configuration & Auto-Homing:** Reads direction jumpers, writes motor parameters (`SR_vFOC`, `1600 mA`, `16` microsteps, `EN=Hold`, stall protection, home/limit settings) in RS485 mode, and runs `0x91` homing to the top limit switch.
2. **Max Physical Height (`Max H`):** Enter the measured distance (`mm`) from the top limit position down to the laser bed (supports `±10` / `±100 mm` quick-step toggle switches and `0.01 mm` encoder steps).
3. **Active Lens Selection:** Toggle `[X]` on the F-Theta lenses you own.
4. **Focal Distance Entry:** Set the base focal distance (`mm`) for each enabled lens (supports quick-step toggle switches and `0.01 mm` encoder steps).

### Main Menu
The top status bar displays live system parameters in compact form — for example **`L70 Z200.00 M12.50 C1`** — showing the active lens shorthand (`L70`–`L300`), current Z-axis height (`Z` in `mm`), workpiece material height (`M` in `mm`), and active steel color offset (`C1`–`C4`, omitted when `Off`).

- **1. Material Height:** Set workpiece thickness (`0.01 mm` precision + quick-step toggle switches). Automatically moves the Z-axis to the updated focal point if homed.
- **2. 3D Engraving:**
  - *Manual mode:* Live Z-axis jogging (`0.01 mm` steps with encoder speed multiplier), retaining the saved Z-position across power cycles.
  - *Auto mode:* Configure engraving duration (`Hours / Min / Sec`) and Z-descent depth (`0.01 mm` precision + quick-step toggle switches). At the `READY!` screen, press the **Pedal / Relay button** (`Pedal: Start 3D`) to send a single start pulse to LightBurn and begin automated linear Z-descent, or press the **Encoder button** (`Encoder: Exit`) to cancel. During a run, hold both **`-10 mm`** and **`-100 mm`** switches simultaneously for **5 seconds** to safely abort and retract the Z-axis back to the starting focal plane.
- **3. Steel Colors:** Select defocus offset (`Off`, `1`, `2`, `3`, `4`) and immediately apply the Z-offset.
- **4. Select Lens:** Switch between your enabled F-Theta lenses and move directly to the new focal height.
- **5. Home z-axis:** Execute the Z-axis homing sequence (`0x91` via MKS `IN_1` in RS485 mode, or `PIN_LIMIT_TOP` in ESD mode) and move to the active lens focal height.
- **6. Setup / Calibrate:**
  - *1. Calibrate Max H:* Automatically homes Z-axis, lets you adjust maximum Z travel height (`mm`, supports quick-step toggle switches), and moves directly to focus upon saving.
  - *2. Edit Lens Focus:* Fine-tune saved focal distances for active lenses (`0.01 mm` + quick-step toggle switches).
  - *3. Edit Color Offsets:* Configure defocus offsets (`-10.00 mm` to `+10.00 mm`) for steel color presets `1`–`4`.
  - *4. Run Setup Wizard:* Re-run the initial configuration wizard.
  - *5. Calibrate Focus:* Live-jog the Z-axis (`0.01 mm` steps) to find optimal focus on a test piece and save the resulting base focal length to the active lens (automatically subtracting current material height and color offset).
  - *6. Configure Motor:* *(RS485 builds only)* Reads direction jumpers, writes `SR_vFOC`, `1600 mA`, `16` microsteps, `EN=Hold`, stall protection, and `0x90` homing/end-limit settings to the MKS SERVO57D after a `YES/NO` confirmation, shows the 4-line summary, and runs automatic Z-axis homing.
  - *7. Calibrate Motor:* *(RS485 builds only)* Runs the MKS SERVO57D 360° magnetic encoder calibration (`0x80`) after a `YES/NO` confirmation, followed by automatic Z-axis homing.
  - *8. Back / Exit:* Return to the main menu.

---

## Project Structure

```text
├── include/
│   ├── Pins.h               # Multi-board hardware GPIO & direction jumper definitions
│   ├── Display.h            # U8g2 OLED UI declarations
│   ├── Encoder.h            # Interrupt-driven quadrature encoder declarations
│   ├── EngravingTrigger.h   # Debounced pedal input & isolated relay trigger
│   ├── RS485Motor.h         # MKS SERVO57D RS485 protocol, config & 48-bit encoder sync
│   ├── ESDMotor.h           # Standard Step/Dir stepper driver
│   └── DummyMotor.h         # Virtual motor driver for offline UI testing
├── src/
│   ├── main.cpp             # State machine, NVRAM management, jump-direction & 3D Auto logic
│   ├── Display.cpp          # OLED screen rendering routines
│   ├── Encoder.cpp          # Quadrature state-machine ISR and button debouncing
│   ├── EngravingTrigger.cpp # Non-blocking pedal debounce & single-shot relay pulse
│   ├── RS485Motor.cpp       # RS485 framing, 0x90 config, 0x91 homing, 0x31 encoder, 0x3E/0x3D stall recovery
│   ├── ESDMotor.cpp         # Step pulse generation, direction inversion & homing
│   └── DummyMotor.cpp       # Simulated movement implementation
├── platformio.ini           # PlatformIO build environments & dependencies
├── LICENSE                  # CC BY-NC-SA 4.0 license text
└── README.md                # Project documentation
```

---

## License

This project is licensed under the **Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0)** license.  
You are free to use, modify, and build upon this project for personal and non-commercial use. **Commercial use, manufacturing, or sale without explicit permission is strictly prohibited.** See the `LICENSE` file for details.