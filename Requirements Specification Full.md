# Requirements Specification

## Arduino Nano Every PTT Sequencer

**Document version:** 1.0
 **Project:** PTT Sequencer
 **Target hardware:** Arduino Nano Every
 **Development environment:** Arduino IDE
 **Prepared from:** Original outline requirements and subsequent user clarifications 

------

# 1. Purpose

This document defines the software requirements for an Arduino Nano Every based PTT sequencer.

The system shall monitor a normally HIGH, active-LOW PTT input. When the PTT input is grounded, the software shall activate four digital outputs in sequence. When the PTT input is released, the software shall deactivate the outputs in reverse sequence.

The four event outputs shall be active HIGH and shall be intended to drive NPN transistor stages, which in turn control MOSFET switches.

------

# 2. Scope

## 2.1 Included

The software shall provide:

- One active-LOW PTT input.
- Four active-HIGH sequenced event outputs.
- Independently configurable forward sequence delays.
- Independently configurable reverse sequence delays.
- Configurable PTT debounce.
- Non-blocking timing using `millis()`.
- Mid-sequence reversal if PTT is released early.
- Mid-reverse recovery if PTT is pressed again.
- A 1 Hz onboard LED heartbeat.
- Optional compile-time serial diagnostics.

## 2.2 Excluded

The following are outside the scope of version 1:

- EEPROM-stored settings.
- Runtime configuration menu.
- Display, buttons, rotary encoder, or user interface.
- True hardware watchdog reset handling.
- Fault detection for external driver circuits.
- Current sensing or MOSFET load monitoring.
- Direct relay or MOSFET gate drive from the Arduino pins.

------

# 3. Target platform

| Item                  | Requirement                    |
| --------------------- | ------------------------------ |
| Microcontroller board | Arduino Nano Every             |
| IDE                   | Arduino IDE                    |
| Programming language  | Arduino C/C++                  |
| Timing method         | `millis()`                     |
| External libraries    | None required                  |
| Serial diagnostics    | Optional, compile-time enabled |
| Watchdog indication   | Onboard LED heartbeat          |

------

# 4. Signal definitions

## 4.1 PTT input

| State | Electrical condition | Meaning      |
| ----- | -------------------- | ------------ |
| HIGH  | Open or pulled up    | PTT inactive |
| LOW   | Grounded             | PTT active   |

The PTT input shall use the Arduino internal pull-up resistor unless the hardware design later specifies an external pull-up.

## 4.2 Event outputs

| State | Electrical condition | Meaning        |
| ----- | -------------------- | -------------- |
| LOW   | 0 V logic output     | Event inactive |
| HIGH  | Logic HIGH output    | Event active   |

This active-HIGH output logic supersedes the original outline statement that the outputs were normally HIGH and grounded during sequencing. The corrected behaviour is:

```
Event inactive = LOW
Event active   = HIGH
```

------

# 5. Pin allocation

The following pin allocation is confirmed.

| Function      | Arduino Nano Every pin | Direction | Normal state | Active state |
| ------------- | ---------------------- | --------- | ------------ | ------------ |
| PTT input     | D2                     | Input     | HIGH         | LOW          |
| Event1        | D4                     | Output    | LOW          | HIGH         |
| Event2        | D5                     | Output    | LOW          | HIGH         |
| Event3        | D6                     | Output    | LOW          | HIGH         |
| Event4        | D7                     | Output    | LOW          | HIGH         |
| Heartbeat LED | `LED_BUILTIN` / D13    | Output    | Flashing     | Flashing     |

All pin assignments shall be defined as constants at the top of the sketch.

Example:

```
const byte PTT_PIN    = 2;
const byte EVENT1_PIN = 4;
const byte EVENT2_PIN = 5;
const byte EVENT3_PIN = 6;
const byte EVENT4_PIN = 7;
```

------

# 6. Configurable constants

The following values shall be configurable near the top of the sketch.

```
const unsigned long DEBOUNCE_MS = 10;

const unsigned long TX_DELAY_EVENT1_TO_EVENT2_MS = 45;
const unsigned long TX_DELAY_EVENT2_TO_EVENT3_MS = 45;
const unsigned long TX_DELAY_EVENT3_TO_EVENT4_MS = 45;

const unsigned long RX_DELAY_EVENT4_TO_EVENT3_MS = 45;
const unsigned long RX_DELAY_EVENT3_TO_EVENT2_MS = 45;
const unsigned long RX_DELAY_EVENT2_TO_EVENT1_MS = 45;

const unsigned long HEARTBEAT_INTERVAL_MS = 500;
```

The heartbeat interval of 500 ms means the onboard LED toggles every 500 ms, giving a full 1 Hz flash cycle.

------

# 7. Functional requirements

## 7.1 Startup and initialisation

**REQ-F-001**
 On power-up or reset, the software shall initialise all event outputs to their inactive state, LOW.

**REQ-F-002**
 The software shall configure the PTT input as an active-LOW digital input.

**REQ-F-003**
 The PTT input shall use `INPUT_PULLUP` by default.

**REQ-F-004**
 The software shall configure `Event1`, `Event2`, `Event3`, and `Event4` as digital outputs.

**REQ-F-005**
 The software shall avoid output glitches during startup.

Recommended implementation pattern:

```
digitalWrite(EVENT1_PIN, LOW);
pinMode(EVENT1_PIN, OUTPUT);
```

This pattern shall be used for each event output.

**REQ-F-006**
 After setup has completed, the onboard LED heartbeat shall begin flashing.

------

## 7.2 Idle behaviour

**REQ-F-010**
 When PTT is inactive and no reverse sequence is running, all event outputs shall be LOW.

**REQ-F-011**
 The system shall remain idle until a valid debounced PTT active condition is detected.

**REQ-F-012**
 An open-circuit PTT input shall be treated as inactive because of the pull-up resistor.

------

## 7.3 PTT debounce

**REQ-F-020**
 The PTT input shall be debounced before it is used by the sequencing logic.

**REQ-F-021**
 The default debounce time shall be 10 ms.

**REQ-F-022**
 The debounce time shall be configurable using a named constant.

**REQ-F-023**
 A PTT state change shall only be accepted after the input has remained stable for the configured debounce period.

**REQ-F-024**
 PTT debounce shall be implemented without blocking the main loop.

------

## 7.4 Forward sequence

**REQ-F-030**
 When a valid active PTT condition is detected, the software shall begin the forward sequence.

**REQ-F-031**
 `Event1` shall go HIGH immediately when the forward sequence begins.

**REQ-F-032**
 After the configured `Event1` to `Event2` delay has elapsed, `Event2` shall go HIGH.

**REQ-F-033**
 After the configured `Event2` to `Event3` delay has elapsed, `Event3` shall go HIGH.

**REQ-F-034**
 After the configured `Event3` to `Event4` delay has elapsed, `Event4` shall go HIGH.

**REQ-F-035**
 Once all four events are active, all four outputs shall remain HIGH for as long as PTT remains grounded.

Default forward sequence:

| Step | Action        | Default timing       |
| ---- | ------------- | -------------------- |
| 1    | `Event1` HIGH | Immediate            |
| 2    | `Event2` HIGH | 45 ms after `Event1` |
| 3    | `Event3` HIGH | 45 ms after `Event2` |
| 4    | `Event4` HIGH | 45 ms after `Event3` |

------

## 7.5 Reverse sequence

**REQ-F-040**
 When a valid PTT release is detected, the software shall begin the reverse sequence.

**REQ-F-041**
 `Event4` shall go LOW immediately on PTT release, provided `Event4` is currently active.

**REQ-F-042**
 After the configured `Event4` to `Event3` release delay has elapsed, `Event3` shall go LOW.

**REQ-F-043**
 After the configured `Event3` to `Event2` release delay has elapsed, `Event2` shall go LOW.

**REQ-F-044**
 After the configured `Event2` to `Event1` release delay has elapsed, `Event1` shall go LOW.

**REQ-F-045**
 Once all events are inactive, the system shall return to idle.

Default reverse sequence:

| Step | Action       | Default timing       |
| ---- | ------------ | -------------------- |
| 1    | `Event4` LOW | Immediate            |
| 2    | `Event3` LOW | 45 ms after `Event4` |
| 3    | `Event2` LOW | 45 ms after `Event3` |
| 4    | `Event1` LOW | 45 ms after `Event2` |

------

# 8. Mid-sequence behaviour

## 8.1 PTT released before forward sequence completes

**REQ-F-050**
 If PTT is released before all four events have activated, the software shall stop advancing forwards and shall reverse from the current active state.

Examples:

| State when PTT is released              | Required behaviour                                           |
| --------------------------------------- | ------------------------------------------------------------ |
| `Event1` active only                    | `Event1` goes LOW                                            |
| `Event1` and `Event2` active            | `Event2` goes LOW, delay, then `Event1` goes LOW             |
| `Event1`, `Event2`, and `Event3` active | `Event3` goes LOW, delay, then `Event2`, delay, then `Event1` |
| All four events active                  | Full reverse sequence from `Event4` to `Event1`              |

**REQ-F-051**
 No inactive event shall be briefly activated as part of reversing from a partial forward sequence.

------

## 8.2 PTT pressed again during reverse sequence

**REQ-F-060**
 If PTT is grounded again while the reverse sequence is running, the software shall stop reversing and resume the forward sequence from the current active state.

Examples:

| State when PTT is pressed again         | Required behaviour                            |
| --------------------------------------- | --------------------------------------------- |
| `Event1` active only                    | Continue forwards by activating `Event2` next |
| `Event1` and `Event2` active            | Continue forwards by activating `Event3` next |
| `Event1`, `Event2`, and `Event3` active | Continue forwards by activating `Event4` next |
| No events active                        | Start again from `Event1`                     |

------

# 9. Timing requirements

**REQ-T-001**
 The software shall use non-blocking timing based on `millis()`.

**REQ-T-002**
 The software shall not use blocking `delay()` calls for sequencing, debounce, LED flashing, or diagnostics.

**REQ-T-003**
 Each forward sequencing delay shall be independently configurable.

**REQ-T-004**
 Each reverse sequencing delay shall be independently configurable.

**REQ-T-005**
 The reverse delays shall be separate from the forward delays.

**REQ-T-006**
 The onboard LED heartbeat shall not affect sequence timing.

**REQ-T-007**
 Optional serial diagnostics shall not affect sequence timing.

**REQ-T-008**
 The default sequencing delay between event changes shall be 45 ms.

**REQ-T-009**
 The default PTT debounce time shall be 10 ms.

**REQ-T-010**
 The default LED heartbeat shall be 1 Hz.

------

# 10. Recommended software architecture

The firmware should be implemented as a small state machine using an active event count.

## 10.1 Active event count model

| Active event count | Event1 | Event2 | Event3 | Event4 |
| ------------------ | ------ | ------ | ------ | ------ |
| 0                  | LOW    | LOW    | LOW    | LOW    |
| 1                  | HIGH   | LOW    | LOW    | LOW    |
| 2                  | HIGH   | HIGH   | LOW    | LOW    |
| 3                  | HIGH   | HIGH   | HIGH   | LOW    |
| 4                  | HIGH   | HIGH   | HIGH   | HIGH   |

This model makes the mid-sequence reversal and re-key behaviour straightforward.

## 10.2 Control principle

```
If debounced PTT is active:
    Increase active event count until it reaches 4.

If debounced PTT is inactive:
    Decrease active event count until it reaches 0.
```

## 10.3 Direction changes

**REQ-S-001**
 The software shall be able to change from forward sequencing to reverse sequencing without resetting the state machine.

**REQ-S-002**
 The software shall be able to change from reverse sequencing to forward sequencing without resetting the state machine.

**REQ-S-003**
 The software shall maintain the current active event count when the sequencing direction changes.

------

# 11. Watchdog LED / heartbeat requirements

**REQ-W-001**
 The onboard LED shall be used as a heartbeat indicator.

**REQ-W-002**
 The heartbeat LED shall flash continuously while the main loop is running.

**REQ-W-003**
 The heartbeat shall be 1 Hz.

**REQ-W-004**
 The heartbeat shall be implemented by toggling the LED every 500 ms.

**REQ-W-005**
 The heartbeat shall continue during:

- Idle.
- Forward sequencing.
- Reverse sequencing.
- Full transmit hold.
- Partial sequence reversal.
- Re-key during reverse sequence.

**REQ-W-006**
 The heartbeat shall use non-blocking timing.

Note: this is a software heartbeat indicator, not a true hardware watchdog reset.

------

# 12. Serial diagnostics requirements

**REQ-D-001**
 Serial diagnostics shall be optional.

**REQ-D-002**
 Serial diagnostics shall be disabled by default.

**REQ-D-003**
 Serial diagnostics shall be enabled using a compile-time flag.

Recommended flag:

```
#define ENABLE_SERIAL_DIAGNOSTICS 0
```

**REQ-D-004**
 When diagnostics are disabled, the firmware shall not require a serial connection to operate.

**REQ-D-005**
 When diagnostics are enabled, the firmware may print startup and state-change messages.

Recommended diagnostic events:

| Event            | Example message    |
| ---------------- | ------------------ |
| Startup complete | `Startup complete` |
| PTT active       | `PTT active`       |
| PTT released     | `PTT released`     |
| Event1 active    | `Event1 HIGH`      |
| Event2 active    | `Event2 HIGH`      |
| Event3 active    | `Event3 HIGH`      |
| Event4 active    | `Event4 HIGH`      |
| Event4 inactive  | `Event4 LOW`       |
| Event3 inactive  | `Event3 LOW`       |
| Event2 inactive  | `Event2 LOW`       |
| Event1 inactive  | `Event1 LOW`       |

**REQ-D-006**
 Diagnostic messages shall only be printed on state changes.

**REQ-D-007**
 Diagnostics shall not print continuously in the main loop.

------

# 13. Electrical interface requirements

## 13.1 PTT input

**REQ-H-001**
 The PTT input shall be suitable for connection to a dry contact, switch, transistor, or open-collector/open-drain output that pulls the input to ground.

**REQ-H-002**
 The PTT input shall not be driven above the Arduino logic supply voltage.

**REQ-H-003**
 The PTT input shall not be driven below ground.

**REQ-H-004**
 If external wiring is long or exposed to RF, suitable filtering, grounding, and protection should be considered in the hardware design.

------

## 13.2 Event outputs

**REQ-H-010**
 The Arduino event outputs shall drive NPN transistor input stages.

**REQ-H-011**
 The NPN transistor stages shall then control MOSFET switches.

**REQ-H-012**
 The Arduino pins shall not directly drive relay coils, RF relays, large capacitive MOSFET gates, or other high-current loads.

**REQ-H-013**
 Each NPN transistor base shall have an appropriate current-limiting resistor.

**REQ-H-014**
 Each MOSFET gate should have appropriate gate resistance and a defined pull-up or pull-down state as required by the hardware design.

**REQ-H-015**
 If any MOSFET-switched load is inductive, suitable flyback or transient protection shall be fitted.

**REQ-H-016**
 The hardware shall be designed so that:

```
Arduino output HIGH = Event active
Arduino output LOW  = Event inactive
```

------

# 14. Safety and fail-safe behaviour

**REQ-SAFE-001**
 On Arduino reset, all event outputs shall be initialised to LOW.

**REQ-SAFE-002**
 An open-circuit PTT input shall result in PTT inactive.

**REQ-SAFE-003**
 The default inactive condition for all event outputs shall be LOW.

**REQ-SAFE-004**
 The software shall not intentionally leave any event output HIGH when PTT is inactive and no reverse sequence is in progress.

**REQ-SAFE-005**
 The software shall not require serial communication to enter a safe idle state.

------

# 15. Maintainability requirements

**REQ-M-001**
 All pin assignments shall be defined as named constants.

**REQ-M-002**
 All timing values shall be defined as named constants.

**REQ-M-003**
 The sketch shall contain comments explaining that PTT is active LOW and event outputs are active HIGH.

**REQ-M-004**
 The sketch shall avoid hard-coded pin numbers inside the sequencing logic.

**REQ-M-005**
 The sketch shall avoid magic numbers inside the sequencing logic.

**REQ-M-006**
 The event outputs shall be referred to as `Event1`, `Event2`, `Event3`, and `Event4`.

**REQ-M-007**
 The software shall compile cleanly in the Arduino IDE for the Arduino Nano Every board.

------

# 16. Acceptance test plan

## Test 1: Startup idle state

**Given** the Arduino is powered with PTT not grounded
 **When** the firmware starts
 **Then** `Event1`, `Event2`, `Event3`, and `Event4` shall all be LOW
 **And** the onboard LED shall flash at 1 Hz.

------

## Test 2: PTT input idle

**Given** the PTT input is open-circuit
 **When** the Arduino is running
 **Then** the PTT state shall be interpreted as inactive
 **And** all event outputs shall remain LOW.

------

## Test 3: Forward sequence

**Given** the system is idle
 **When** PTT is grounded and remains grounded
 **Then** the following sequence shall occur:

| Time   | Expected output state |
| ------ | --------------------- |
| 0 ms   | `Event1` HIGH         |
| 45 ms  | `Event2` HIGH         |
| 90 ms  | `Event3` HIGH         |
| 135 ms | `Event4` HIGH         |

The actual timings shall follow the configured delay constants.

------

## Test 4: Full transmit hold

**Given** all four events are active
 **When** PTT remains grounded
 **Then** `Event1`, `Event2`, `Event3`, and `Event4` shall remain HIGH.

------

## Test 5: Reverse sequence

**Given** all four events are active
 **When** PTT is released
 **Then** the following sequence shall occur:

| Time   | Expected output state |
| ------ | --------------------- |
| 0 ms   | `Event4` LOW          |
| 45 ms  | `Event3` LOW          |
| 90 ms  | `Event2` LOW          |
| 135 ms | `Event1` LOW          |

The actual timings shall follow the configured reverse delay constants.

------

## Test 6: Release after Event1 only

**Given** PTT is grounded
 **And** only `Event1` has gone HIGH
 **When** PTT is released before `Event2` goes HIGH
 **Then** `Event1` shall go LOW
 **And** `Event2`, `Event3`, and `Event4` shall remain LOW.

------

## Test 7: Release after Event2

**Given** PTT is grounded
 **And** `Event1` and `Event2` have gone HIGH
 **When** PTT is released before `Event3` goes HIGH
 **Then** `Event2` shall go LOW
 **And** after the configured reverse delay, `Event1` shall go LOW.

------

## Test 8: Release after Event3

**Given** PTT is grounded
 **And** `Event1`, `Event2`, and `Event3` have gone HIGH
 **When** PTT is released before `Event4` goes HIGH
 **Then** `Event3` shall go LOW
 **And** after the configured reverse delay, `Event2` shall go LOW
 **And** after the next configured reverse delay, `Event1` shall go LOW.

------

## Test 9: Re-key during reverse

**Given** the reverse sequence is running
 **When** PTT is grounded again
 **Then** the reverse sequence shall stop
 **And** the forward sequence shall continue from the current active event count.

------

## Test 10: Debounce

**Given** the PTT input changes state briefly for less than the configured debounce period
 **When** the firmware is running
 **Then** the sequencer shall not falsely start, stop, or reverse.

------

## Test 11: Configurable forward delay

**Given** `TX_DELAY_EVENT1_TO_EVENT2_MS` is changed
 **When** the firmware is recompiled and uploaded
 **Then** only the delay between `Event1` and `Event2` shall change.

------

## Test 12: Configurable reverse delay

**Given** `RX_DELAY_EVENT4_TO_EVENT3_MS` is changed
 **When** the firmware is recompiled and uploaded
 **Then** only the delay between `Event4` going LOW and `Event3` going LOW shall change.

------

## Test 13: Heartbeat during sequencing

**Given** the firmware is running
 **When** the sequencer is idle, sequencing forwards, sequencing backwards, or holding all outputs active
 **Then** the onboard LED shall continue flashing at 1 Hz.

------

## Test 14: Serial diagnostics disabled

**Given** serial diagnostics are disabled
 **When** the firmware runs
 **Then** the firmware shall operate normally without requiring the Serial Monitor.

------

## Test 15: Serial diagnostics enabled

**Given** serial diagnostics are enabled
 **When** PTT is pressed and released
 **Then** state-change messages may be printed to the serial port
 **And** the sequence timing shall remain correct.

------

# 17. Traceability summary

| Original / clarified need                    | Requirement coverage |
| -------------------------------------------- | -------------------- |
| Arduino Nano Every                           | Sections 3, 15       |
| Arduino IDE                                  | Sections 3, 15       |
| Digital PTT input                            | Sections 4, 5, 7     |
| PTT normally HIGH, grounded when active      | Sections 4, 7        |
| Four sequenced outputs                       | Sections 4, 5, 7     |
| Outputs active HIGH                          | Sections 4, 7, 13    |
| 45 ms default delay                          | Sections 6, 7, 9     |
| Individually configurable forward delays     | Sections 6, 9        |
| Individually configurable reverse delays     | Sections 6, 9        |
| Reverse sequence on PTT release              | Section 7.5          |
| Reverse from current state if released early | Section 8.1          |
| Resume forward if re-keyed during reverse    | Section 8.2          |
| Onboard LED watchdog indication              | Section 11           |
| 1 Hz LED flash                               | Section 11           |
| Configurable 10 ms debounce                  | Sections 6, 7.3      |
| Optional serial diagnostics                  | Section 12           |
| NPN drivers controlling MOSFET switches      | Section 13           |

------

# 18. Implementation recommendation

The firmware should be implemented as a non-blocking `millis()` state machine using an active event count from 0 to 4.

This approach is preferred because it:

- Handles normal forward sequencing cleanly.
- Handles reverse sequencing cleanly.
- Handles early PTT release without special-case code.
- Handles re-key during reverse without resetting the sequence.
- Keeps the heartbeat LED responsive.
- Keeps optional serial diagnostics from affecting sequence timing.

The next practical step is to write the Arduino sketch directly from this specification.