Adaptive Four-Lane Traffic Signal Prototype
An ESP8266-based educational model that reads four digital IR vehicle-presence sensors and controls twelve red, yellow, and green LEDs. The ESP8266 communicates with a 16-bit MCP23017 I²C I/O expander; two ULN2803A driver arrays switch the LEDs.

Suggested GitHub repository name: adaptive-traffic-signal-esp8266

Suggested repository description: Educational four-lane adaptive traffic signal model using an ESP8266, IR presence sensors, an MCP23017 expander, and LED drivers.
Status: Complete repository design and source package; the sketch has not been hardware-validated. This is a classroom model, not a road-ready traffic controller.

What it does
- Gives one lane green at a time, with yellow transition and an all-red clearance interval.
- Selects waiting lanes in round-robin order, skipping lanes without detected demand.
- Ends green after a minimum duration when the lane clears, extends it while presence continues, and enforces a maximum green duration.
- Uses an I²C expander for all 4 sensor inputs and 12 signal outputs, leaving the ESP8266’s flash, boot, and serial pins unused.
The IR sensors provide binary presence only. They do not count vehicles or measure queue length.
Hardware design
The NodeMCU uses D2/GPIO4 for SDA and D1/GPIO5 for SCL. One MCP23017 provides four sensor inputs and twelve control outputs. The outputs feed two ULN2803A arrays, which sink the LED current from a separate 5 V rail. Each LED gets its own series resistor.

Main components
- ESP8266 NodeMCU development board
- MCP23017 I²C 16-bit I/O expander breakout, powered at 3.3 V
- Two ULN2803A or compatible 8-channel low-side driver arrays
- Four digital IR obstacle/vehicle-presence sensor modules with 3.3 V-compatible outputs
- Four red, four yellow, and four green LEDs
- Twelve LED resistors; 470 Ω is a conservative starting value for the 5 V LED rail and ULN2803A sinks
- Twelve 10 kΩ pull-down resistors on the MCP-to-ULN input lines (or equivalent resistor arrays)
- Regulated 5 V supply for the LED rail, USB cable for NodeMCU, breadboard, jumper wires
Check the exact sensor and LED datasheets before assembly. If an IR module’s output can exceed 3.3 V, use a level shifter or divider before the MCP23017 input.
Build and upload
1. Assemble the circuit from docs/wiring.md. Keep the LED 5 V rail separate from the NodeMCU 3.3 V rail, and connect the grounds together.
2. Install Arduino IDE and the ESP8266 Arduino Core. Select a NodeMCU 1.0 (ESP-12E Module) board profile matching your board.
3. Open src/adaptive_traffic_signal.ino. The sketch uses Wire from the ESP8266 Arduino Core; it needs no extra third-party Arduino library.
4. Confirm the MCP23017 address is 0x20 (A0, A1, and A2 tied low) and confirm the IR sensor output polarity matches SENSOR_ACTIVE_LOW in the sketch.
5. Select the NodeMCU serial port and upload.
6. After power-up, check the serial monitor at 115200 baud. The model should initialize to all red before processing sensor demand.
For exact pin and channel assignments, see the wiring guide. For Arduino board setup, see docs/setup.md.
Timing defaults
The sketch starts with 3 s minimum green, up to 10 s maximum green, a 1.2 s gap-out interval, 1.5 s yellow, and 0.5 s all-red clearance. These are demonstration values and are configurable near the top of the sketch. They are not road-engineering timings.
Repository map
- src/adaptive_traffic_signal.ino — ESP8266 sketch and MCP23017 register access
- docs/overview.md — project objective and operating assumptions
- docs/architecture.md — software and hardware architecture
- docs/hardware.md and docs/wiring.md — component choices and connection details
- docs/algorithm.md and docs/flowchart.md — signal selection and sequence
- docs/setup.md — Arduino installation and upload
- docs/testing.md — bench test plan; results are intentionally not claimed
- docs/troubleshooting.md — common wiring and software faults
- docs/limitations.md and docs/future-scope.md — known gaps and next steps
- resources/components.md and resources/references.md — bill of materials and primary sources
- CONTRIBUTING.md — contribution guidance
Safety and validation
This model does not implement pedestrian phases, turning conflicts, emergency-vehicle preemption, redundant sensors, certified timing, conflict monitoring, a watchdog-driven safe state, or fault-tolerant signal heads. An I²C or power failure can leave the physical model dark or in an unknown state. Never connect it to public-road equipment.

Follow the bench test plan before calling your own build operational. No hardware test results are included in this repository package.
