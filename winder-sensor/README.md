# DIY 1.75mm Filament Extruder Tension & Speed Sensor Mod

A mechanical tension and slack-sensing upgrade for a custom **1.75mm 3D printer filament extruder** line. This modification replaces an unreliable laser-based filament position sensor with a lightweight mechanical linkage, **PC817 optocoupler** position sensing across three control zones, **upper/lower limit switches** for fail-safe protection, and a **buzzer alarm** for abnormal states.

---

## Why Replace the Laser Sensor?

The original setup used a laser beam to track the filament as it moved at varying speeds between extrusion, pulling, and spooling stages. In real operation, it suffered from key issues:

* **Beam misalignment / drift:** Airflow drafts or slight lateral movement caused the filament to slip out of the laser path.
* **Control & spooling failures:** Losing filament detection disrupted speed/tension regulation and ruined spool winding consistency.

---

## New Sensor Mechanism

The new sensor is designed to apply minimal mechanical load so it does not stretch, deform, or drag warm/freshly extruded 1.75mm filament:

1. **Filament Guide Ring & Lightweight Rod:** The filament passes through a guide ring attached to a thin, low-mass rod. As filament slack or tension changes, the rod moves smoothly with almost zero resistance.
2. **Optocoupler Array (3-Zone Sensing):** The rod moves through three **PC817** optocoupler stages to detect three distinct states:
   * **Top sensor (`opto1`):** Increases winder/puller speed gradually (`SPEED_MAX`) to take up slack and lift the arm.
   * **Middle sensor (`opto2`):** Maintains steady target speed (`SPEED_MID`) for balanced winding.
   * **Bottom sensor (`opto3`):** Reduces speed gradually (`SPEED_MIN`) to relieve tension.
3. **Upper & Lower Limit Switches (`sw1`, `sw2`):** Two mechanical limit switches at the top and bottom extremes decelerate the motor quickly and trigger an alarm if held past the timeout (`LIMIT_STOP_MS`).
4. **Buzzer & Status Indicators:** A buzzer (`BUZ1` driven via `Q2` BC337) and three status LEDs (`led1`–`led3`) provide clear feedback for startup waiting, normal operation, manual speed adjustments, and alarm states.

---

## Bill of Materials (BOM)

### Electronic Components

| Component | Designators | Value / Model | Quantity | Notes / Function |
| :--- | :--- | :--- | :---: | :--- |
| **Microcontroller** | — | Arduino Nano | 1 | Main controller board |
| **Optocoupler** | `U1`, `U2`, `U3` | PC817 | 3 | 3-zone optical position sensing |
| **N-Channel MOSFET** | `Q1` | IRF3205 | 1 | 12V DC motor PWM speed driver |
| **NPN Transistor** | `Q2` | BC337 | 1 | Buzzer driver transistor |
| **Buzzer** | `BUZ1` | 12V Buzzer | 1 | Audible alerts & alarm notifications |
| **Potentiometer** | `RV1` | 1kΩ | 1 | Speed potentiometer (`pot`, reserved for future use) |
| **LED Indicators** | `D1`, `D2`, `D3` | Standard LED | 3 | Zone status indicators (`led1`–`led3`) |
| **Limit Switches** | `sw1`, `sw2` | Mechanical Limit Switch | 2 | Top & bottom travel safety limits (`NO -> GND`) |
| **Push Buttons** | `swc1`, `swc2`, `swc3` | Tactile / Control Switch | 3 | Start/mode toggle & manual speed up/down |
| **Resistor (330Ω)** | `R3` | 330Ω | 1 | Current-limiting resistor for PC817 IR LEDs |
| **Resistor (240Ω)** | `R4`, `R5`, `R6` | 240Ω | 3 | Current-limiting resistors for status LEDs |
| **Resistor (10kΩ)** | `R1`, `R2`, `R7`, `R8`, `R9`, `R10`, `R11` + (`18K` part) | 10kΩ | 8 | Pull-up resistors for switches & optocoupler outputs* |

> *\*Note on schematic: The collector pull-up resistor on `opto2` is labeled `18K` as its designator with a `10k` value.*

### Mechanical & Custom Parts (`CAD&STL/` & `Print-files/`)

| Part | Quantity | Description |
| :--- | :---: | :--- |
| **Sensor Bracket & Housing** | 1 set | 3D-printed mounts for optocouplers and limit switches |
| **Filament Guide Ring** | 1 | Low-friction ring guiding 1.75mm filament |
| **Lightweight Sensing Rod** | 1 | Thin, low-mass rod moving between the optocouplers |

---

## Pinout (`Firmware/winder_code.ino` & Schematic)

| Pin | Signal / Variable | Connected Component | Description |
| :---: | :--- | :--- | :--- |
| **A0** | `LIMIT_SW1` (`sw1`) | Upper Limit Switch + `R2` (10kΩ pull-up) | Top limit switch (`INPUT_PULLUP`, active LOW) |
| **A1** | `SENSOR_TOP` (`opto1`) | `U1` (PC817) + `R7` (10kΩ pull-up) | Top position optocoupler (analog read) |
| **A2** | `SENSOR_MID` (`opto2`) | `U2` (PC817) + `10kΩ` pull-up | Middle position optocoupler (analog read) |
| **A3** | `SENSOR_BOTTOM` (`opto3`) | `U3` (PC817) + `R9` (10kΩ pull-up) | Bottom position optocoupler (analog read) |
| **A4** | `LIMIT_SW2` (`sw2`) | Lower Limit Switch + `R1` (10kΩ pull-up) | Bottom limit switch (`INPUT_PULLUP`, active LOW) |
| **A5** | `POT_PIN` (`pot`) | `RV1` (1kΩ Potentiometer) | Speed potentiometer (reserved for future tuning) |
| **D2** | `LED_TOP` (`led1`) | `D1` LED + `R4` (240Ω) | Top zone indicator LED |
| **D3** | `LED_MID` (`led2`) | `D2` LED + `R5` (240Ω) | Middle zone indicator LED |
| **D4** | `LED_BOTTOM` (`led3`) | `D3` LED + `R6` (240Ω) | Bottom zone indicator LED |
| **D5** | `BUZZER_PIN` (`buzzer`) | `Q2` (BC337) + `BUZ1` (12V Buzzer) | Buzzer control output |
| **D6** | `MOTOR_PIN` (`motor`) | `Q1` (IRF3205) Gate | 12V DC motor PWM output |
| **D7** | `SWC1` (`swc1`) | Control Switch 1 + `R8` (10kΩ pull-up) | Start / toggle Auto-Manual mode (hold 3s in alarm to reset) |
| **D8** | `SWC2` (`swc2`) | Control Switch 2 + `R10` (10kΩ pull-up) | Increase speed (manual mode) |
| **D9** | `SWC3` (`swc3`) | Control Switch 3 + `R11` (10kΩ pull-up) | Decrease speed (manual mode) |

---

## Repository Structure

```text
├── README.md                  # Project overview, BOM, pinout, and mechanism guide
├── CAD&STL/                   # CAD files (FreeCAD, STL)
├── Firmware/                  # Arduino sketch (winder_code.ino)
├── Media/                     # Photos and visual references
├── Print-files/               # Slicer / 3MF print project files
└── Wiring/                    # Schematic files and wiring diagrams

```