<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/header-dark.svg">
    <img src="assets/header-light.svg" width="100%" alt="Evacurate — a two-room emergency exit system by Omar Mostafa">
  </picture>
</p>

**An alarm tells people something is wrong. This one also gets them out.**

Evacurate is a two-room emergency evacuation prototype. An Arduino Uno watches each room for fire and gas. When a room turns dangerous it opens both exit doors, switches the LEDs to red, sounds a different alarm for fire and for gas, and puts the room that is in trouble on the LCD.

Built for a Physics & Electronics course at the Faculty of Computers and Information Technology, Innovation University. Team 6 · FANTIX · G14.

[Original repository](https://github.com/Omar-Mohamad/Evacurate) · [Tinkercad simulation](https://www.tinkercad.com/things/24eXI0Nyjd1-smart-emergency-exit-simulation?sharecode=QobTnE11ZpvVHIsty8xoRQfNblRxFRsoLzp6GKO8SU0)

<p align="center"><img src="assets/poster.png" alt="Evacurate A2 poster: overview, aim, architecture, hardware, firmware method, test results, future work and team on one page" width="620"></p>

The poster above is the project on one page: architecture, hardware, firmware method, the six test results, and the team.

The prototype answers in about **0.4 s**, passes **6 of 6** test scenarios, and opens **2 exits** automatically.

## The build

![The electronics powered up on the bench](assets/build-lit.jpg)

Powered up on the bench: the 16×2 LCD backlit, both servos wired in, an MQ-2 and a flame module jumpered in beside the breadboard, and the red LEDs glowing.

| | | |
| :---: | :---: | :---: |
| [<img src="assets/build-shell.jpg" alt="The maquette before the electronics">](assets/build-shell.jpg) | [<img src="assets/build-finished.jpg" alt="The finished two-room maquette">](assets/build-finished.jpg) | [<img src="assets/prototype-photo.jpg" alt="The real finished prototype on a table: two white foam-board rooms with their doors, wiring and an Arduino beside them, and the Evacurate project poster standing behind">](assets/prototype-photo.jpg) |
| The maquette before the electronics: two rooms built and the door openings cut. | The finished two-room maquette: both rooms with their doors, the Arduino and breadboard sitting at the back. | The real prototype, finished: the two rooms on the table with their doors and wiring, the electronics laid out beside the house, and the project poster behind. |



---

## How it works

![System architecture](assets/block-diagram.svg)

Two MQ-2 gas sensors sit on the analog inputs and two IR flame modules on the digital inputs, all read by one Arduino Uno. The loop polls every 200 ms and never blocks, so the LCD, the buzzer pattern and the servos keep updating while it senses.

Sensing turns into an alarm in three steps:

- **Gas** — three consecutive readings above an ADC threshold of 400.
- **Fire** — two consecutive `HIGH` reads from the flame module.
- **Priority** — fire outranks gas, and both latch into EEPROM, so a power cut does not clear an alarm.

## Alarm logic

![State machine](assets/state-machine.svg)

On boot the system is in warm-up: the MQ-2 heaters need 30 seconds to stabilise, so the doors stay open and the LCD reads `SENSORS WARMING`. Fire still alarms during that window; gas is deliberately ignored until the warm-up ends, because the readings cannot be trusted yet.

Clearing an alarm is deliberately awkward. Both gas readings have to sit at or below 400 for a full second while the reset button is held for a second, and both flame inputs have to read clear at the moment the hold completes. The two timers run side by side, so the quickest clear is about one second. Nothing clears by itself, and a bumped button does nothing.

## Wiring

![Wiring map](assets/wiring.svg)

### Pin map

| Function | Component | Pin | Notes |
| :--- | :--- | :---: | :--- |
| Gas, Room 1 | MQ-2 `AO` | `A0` | Analog, threshold > 400 |
| Gas, Room 2 | MQ-2 `AO` | `A1` | Analog, threshold > 400 |
| Flame, Room 1 | IR module `D0` | `D2` | `HIGH` = fire |
| Flame, Room 2 | IR module `D0` | `D3` | `HIGH` = fire |
| Green LEDs | 2 × 5 mm green | `D5` | One 330 Ω resistor each |
| Red LEDs | 2 × 5 mm red | `D6` | One 330 Ω resistor each |
| Buzzer | Active buzzer via BC547 | `D8` | `D8` → 1 kΩ → base |
| Door A | SG90 servo | `D9` | 0° closed, 90° open |
| Door B | SG90 servo | `D10` | 0° closed, 90° open |
| Reset | Tactile button | `A3` | `INPUT_PULLUP`, to GND |
| LCD | 16×2 with I2C backpack | `A4`, `A5` | Address `0x27` |

Two power sources, one common ground: the Arduino runs from USB, while the servos and the MQ-2 heaters run from a separate 5V/2A supply. That rail is what fixed the servo resets.

### Power and ground

Two sources, one common ground. The Arduino runs from USB. The servos and the two MQ-2 heaters run from a separate 5V/2A supply, because two servos moving pull about 500 mA on top of the rest and the USB port cannot give it. Never feed 5 V back into the Arduino's 5V pin; the barrel jack takes 7-12 V only.

The flame modules, LCD, LEDs and buzzer take 5 V from the Arduino; only the two MQ-2 heaters sit on the external rail. Each LED has its own 330 Ω resistor, and the four LEDs run as two pairs: green on `D5`, red on `D6`. The reset button sits between `A3` and `GND` with no resistor, using the internal pull-up. Every ground, the charger's included, meets at one point.

## Hardware

| # | Component | Qty | Notes |
| :-: | :--- | :-: | :--- |
| 1 | Arduino Uno R3 (ATmega328P) | 1 | USB powered |
| 2 | MQ-2 gas / smoke module | 2 | Analog output, on the 5V/2A rail |
| 3 | IR flame sensor module | 2 | Digital output, `HIGH` = fire |
| 4 | SG90 micro servo | 2 | Exit door A and B |
| 5 | 16×2 LCD with I2C backpack | 1 | Address `0x27` |
| 6 | 5V active buzzer | 1 | Two alarm patterns |
| 7 | BC547 NPN + 1 kΩ resistor | 1 each | Buzzer driver, protects the pin |
| 8 | 5 mm LEDs, 2 green and 2 red | 4 | Room status |
| 9 | 330 Ω resistors | 4 | One per LED |
| 10 | Tactile push button | 1 | Manual reset |
| 11 | 5V/2A supply with DC jack | 1 | Servos and gas heaters |
| 12 | Breadboard and jumpers | 1 set | Shared common ground |

## Firmware

`firmware/Evacurate.ino` is the team's firmware, written by Omar Mohamed Abdelhakeem Wahba Neama and first published at [Omar-Mohamad/Evacurate](https://github.com/Omar-Mohamad/Evacurate). It is included here unchanged so this repository stands on its own.

| Setting | Value |
| :--- | :--- |
| Sample interval | 200 ms, non-blocking |
| Gas threshold | ADC above 400, 3 consecutive reads |
| Flame confirmation | 2 consecutive `HIGH` reads |
| Sensor warm-up | 30 s, doors held open |
| Reset | 1 s hold while both gas readings stay clear for 1 s |
| Door angles | 0° closed, 90° open |
| Buzzer, fire | 200 ms on / 200 ms off |
| Buzzer, gas | 400 ms on / 600 ms off |
| EEPROM | Room 1 at `0x00`, Room 2 at `0x01`, signature `0xA5` at `0x02` |

The LCD has four states: `SYSTEM STATUS`, `SENSORS WARMING`, `FIRE - EVACUATE` and `GAS - EVACUATE`. Boot shows `SMART EMERGENCY` / `EXIT STARTING`, then `SENSORS WARMING` for the first 30 seconds, and after that it settles on `SYSTEM STATUS` unless an alarm is latched. The second line shows both rooms, as in `R1:SAFE R2:GAS`.

Libraries: `LiquidCrystal_I2C` from the Arduino library manager. `Wire`, `Servo` and `EEPROM` ship with the AVR core.

## Fail-safe choices

Four decisions the team made so the prototype fails towards open, not shut:

- **Doors fail open.** They stay open through the 30 second warm-up, when the sensors cannot be trusted yet.
- **Alarms latch in EEPROM.** A power cut does not quietly reset the system to safe.
- **Servos on their own rail.** The 5V/2A supply keeps servo current off the Arduino's 500 mA USB fuse.
- **BC547 on the buzzer.** The transistor drives the buzzer instead of the pin.

## Test results

Six scenarios, all six passed:

| Scenario | Result |
| :--- | :--- |
| Boot and 30 s sensor warm-up | PASS |
| Normal safe idle state | PASS |
| Fire in Room 1, detected in about 0.4 s | PASS |
| Gas in Room 2, slow buzzer alarm | PASS |
| Fire priority and power-loss recovery | PASS |
| Gated manual reset, hold 1 s | PASS |

## The simulation

The circuit was built and debugged in Tinkercad before it was wired for real. The LCD in that shot is from an earlier version of the sketch, and it reads `ROOM 1: SAFE` and `ROOM 2: SAFE`:

![Tinkercad build](assets/tinkercad-build.png)

[Open the simulation](https://www.tinkercad.com/things/24eXI0Nyjd1-smart-emergency-exit-simulation?sharecode=QobTnE11ZpvVHIsty8xoRQfNblRxFRsoLzp6GKO8SU0)

## Team

Evacurate was built by Team 6, FANTIX · G14, Physics & Electronics, at the Faculty of Computers and Information Technology, Innovation University. I led the build. The original repository is Omar Mohamed's, at [Omar-Mohamad/Evacurate](https://github.com/Omar-Mohamad/Evacurate); this repository is my own documentation of the same project.

| Member | Contribution |
| :--- | :--- |
| **Omar Mohamed Abdelkader Mohamed Mostafa** *(me)* | Team lead. Maquette design and construction, door fabrication, component mounting, coordination. |
| **Omar Mohamed Abdelhakeem Wahba Neama** | Tinkercad simulation, `Evacurate.ino` firmware, BC547 driver and power rail design, hardware wiring. |
| **Mazen Abd El Moaty Ibrahim Mohamed Mahmoud** | Maquette assembly, door hinge mechanics, wire routing. |
| **Kareem Sameh Ahmed** | Functional testing, sensor threshold validation, scenario verification. |

Supervised by Dr. Romany Onsi and TA. Esraa Ibrahim, under the patronage of the Dean, Prof. Dr. Lamiaa Elrefaei.

## What's next

Three things the team wanted to add and did not get to in this build:

- **ESP32 wireless alerts.** Send the alarm to phones instead of only the room.
- **LED arrow strips.** Guide people towards the exit, not just light it.
- **Battery backup.** Keep the doors powered when the mains drops.

## Credits

- Firmware, simulation and the original documentation: [Omar-Mohamad/Evacurate](https://github.com/Omar-Mohamad/Evacurate)
- Circuit simulation: [Smart Emergency Exit Simulation on Tinkercad](https://www.tinkercad.com/things/24eXI0Nyjd1-smart-emergency-exit-simulation?sharecode=QobTnE11ZpvVHIsty8xoRQfNblRxFRsoLzp6GKO8SU0)
- This repository: the poster, the diagrams and the documentation above.

> Educational hardware prototype built for a Physics & Electronics course. Not a certified life-safety appliance.
