/*
  PTT Sequencer for Arduino Nano Every

  Target board:
    Arduino Nano Every

  Development environment:
    Arduino IDE

  Behaviour:
    - PTT input is normally HIGH and active when grounded.
    - Event outputs are normally LOW and active HIGH.
    - When PTT is grounded:
        Event1 HIGH -> delay -> Event2 HIGH -> delay -> Event3 HIGH -> delay -> Event4 HIGH
    - When PTT is released:
        Event4 LOW -> delay -> Event3 LOW -> delay -> Event2 LOW -> delay -> Event1 LOW
    - If PTT is released before the forward sequence completes, the sequence reverses from
      the current active event.
    - If PTT is pressed again during the reverse sequence, the sequence resumes forwards
      from the current active event count.
    - The onboard LED flashes at 1 Hz as a software heartbeat.

  Electrical logic:
    PTT input:
      HIGH = inactive
      LOW  = active / grounded

    Event outputs:
      LOW  = inactive
      HIGH = active

  Hardware note:
    The event outputs are intended to drive NPN transistor stages, which then control
    MOSFET switches. Do not directly drive relay coils or high-current loads from
    the Arduino I/O pins.
*/


// -----------------------------------------------------------------------------
// User configuration
// -----------------------------------------------------------------------------

#define ENABLE_SERIAL_DIAGNOSTICS 0   // Set to 1 to enable Serial diagnostics


// Pin allocation
const byte PTT_PIN    = 2;
const byte EVENT1_PIN = 4;
const byte EVENT2_PIN = 5;
const byte EVENT3_PIN = 6;
const byte EVENT4_PIN = 7;


// Logic states
const byte PTT_ACTIVE_STATE     = LOW;
const byte PTT_INACTIVE_STATE   = HIGH;

const byte EVENT_ACTIVE_STATE   = HIGH;
const byte EVENT_INACTIVE_STATE = LOW;


// Timing configuration
const unsigned long DEBOUNCE_MS = 10;

const unsigned long TX_DELAY_EVENT1_TO_EVENT2_MS = 45;
const unsigned long TX_DELAY_EVENT2_TO_EVENT3_MS = 45;
const unsigned long TX_DELAY_EVENT3_TO_EVENT4_MS = 45;

const unsigned long RX_DELAY_EVENT4_TO_EVENT3_MS = 45;
const unsigned long RX_DELAY_EVENT3_TO_EVENT2_MS = 45;
const unsigned long RX_DELAY_EVENT2_TO_EVENT1_MS = 45;

// LED toggles every 500 ms, giving a full 1 Hz flash cycle.
const unsigned long HEARTBEAT_INTERVAL_MS = 500;


// -----------------------------------------------------------------------------
// Internal constants and variables
// -----------------------------------------------------------------------------

const byte EVENT_COUNT = 4;

const byte EVENT_PINS[EVENT_COUNT] = {
  EVENT1_PIN,
  EVENT2_PIN,
  EVENT3_PIN,
  EVENT4_PIN
};

enum SequenceDirection {
  SEQ_IDLE,
  SEQ_FORWARD,
  SEQ_REVERSE
};

SequenceDirection currentDirection = SEQ_IDLE;

// Number of currently active events:
//   0 = all LOW
//   1 = Event1 HIGH
//   2 = Event1 and Event2 HIGH
//   3 = Event1, Event2 and Event3 HIGH
//   4 = all events HIGH
byte activeEventCount = 0;

// Sequencer timing
unsigned long sequenceTimerStartedAt = 0;
unsigned long currentStepDelayMs = 0;

// PTT debounce state
byte lastRawPttReading = PTT_INACTIVE_STATE;
byte stablePttReading = PTT_INACTIVE_STATE;
bool debouncedPttActive = false;
unsigned long lastPttChangeTime = 0;

// Heartbeat LED state
bool heartbeatLedState = false;
unsigned long lastHeartbeatToggleTime = 0;


// -----------------------------------------------------------------------------
// Diagnostics helpers
// -----------------------------------------------------------------------------

void debugBegin()
{
#if ENABLE_SERIAL_DIAGNOSTICS
  Serial.begin(115200);
  Serial.println(F("PTT Sequencer starting"));
#endif
}


void debugPrint(const __FlashStringHelper *message)
{
#if ENABLE_SERIAL_DIAGNOSTICS
  Serial.println(message);
#else
  (void)message;
#endif
}


void debugPttState(bool active)
{
#if ENABLE_SERIAL_DIAGNOSTICS
  if (active) {
    Serial.println(F("PTT active"));
  } else {
    Serial.println(F("PTT released"));
  }
#else
  (void)active;
#endif
}


void debugEventChange(byte eventNumber, bool active)
{
#if ENABLE_SERIAL_DIAGNOSTICS
  Serial.print(F("Event"));
  Serial.print(eventNumber);

  if (active) {
    Serial.println(F(" HIGH"));
  } else {
    Serial.println(F(" LOW"));
  }
#else
  (void)eventNumber;
  (void)active;
#endif
}


// -----------------------------------------------------------------------------
// Setup
// -----------------------------------------------------------------------------

void setup()
{
  debugBegin();

  // Configure PTT input. Internal pull-up means open circuit = inactive.
  pinMode(PTT_PIN, INPUT_PULLUP);

  // Initialise event outputs safely.
  // Write the inactive state before setting the pins as outputs to minimise glitches.
  for (byte i = 0; i < EVENT_COUNT; i++) {
    digitalWrite(EVENT_PINS[i], EVENT_INACTIVE_STATE);
    pinMode(EVENT_PINS[i], OUTPUT);
  }

  // Initialise heartbeat LED.
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  // Initialise debounce state from the actual PTT input.
  lastRawPttReading = digitalRead(PTT_PIN);
  stablePttReading = lastRawPttReading;
  debouncedPttActive = (stablePttReading == PTT_ACTIVE_STATE);
  lastPttChangeTime = millis();

  // Initialise sequencer state.
  activeEventCount = 0;
  currentDirection = SEQ_IDLE;
  sequenceTimerStartedAt = millis();
  currentStepDelayMs = 0;

  debugPrint(F("Startup complete"));
}


// -----------------------------------------------------------------------------
// Main loop
// -----------------------------------------------------------------------------

void loop()
{
  updateHeartbeat();
  updatePttDebounce();
  updateSequencer();
}


// -----------------------------------------------------------------------------
// Heartbeat LED
// -----------------------------------------------------------------------------

void updateHeartbeat()
{
  const unsigned long now = millis();

  if (now - lastHeartbeatToggleTime >= HEARTBEAT_INTERVAL_MS) {
    lastHeartbeatToggleTime = now;

    heartbeatLedState = !heartbeatLedState;
    digitalWrite(LED_BUILTIN, heartbeatLedState ? HIGH : LOW);
  }
}


// -----------------------------------------------------------------------------
// PTT debounce
// -----------------------------------------------------------------------------

void updatePttDebounce()
{
  const unsigned long now = millis();
  const byte rawReading = digitalRead(PTT_PIN);

  if (rawReading != lastRawPttReading) {
    lastRawPttReading = rawReading;
    lastPttChangeTime = now;
  }

  if (now - lastPttChangeTime >= DEBOUNCE_MS) {
    if (rawReading != stablePttReading) {
      stablePttReading = rawReading;

      const bool newPttActive = (stablePttReading == PTT_ACTIVE_STATE);

      if (newPttActive != debouncedPttActive) {
        debouncedPttActive = newPttActive;
        debugPttState(debouncedPttActive);
      }
    }
  }
}


// -----------------------------------------------------------------------------
// Sequencer
// -----------------------------------------------------------------------------

void updateSequencer()
{
  const unsigned long now = millis();

  const SequenceDirection desiredDirection = getDesiredDirection();

  // If the required direction has changed, restart timing for the new direction.
  if (desiredDirection != currentDirection) {
    currentDirection = desiredDirection;
    sequenceTimerStartedAt = now;

    if (currentDirection == SEQ_FORWARD) {
      currentStepDelayMs = getInitialForwardDelay();
    } else if (currentDirection == SEQ_REVERSE) {
      currentStepDelayMs = getInitialReverseDelay();
    } else {
      currentStepDelayMs = 0;
    }
  }

  if (currentDirection == SEQ_IDLE) {
    return;
  }

  if (now - sequenceTimerStartedAt < currentStepDelayMs) {
    return;
  }

  if (currentDirection == SEQ_FORWARD) {
    stepForward(now);
  } else if (currentDirection == SEQ_REVERSE) {
    stepReverse(now);
  }
}


SequenceDirection getDesiredDirection()
{
  if (debouncedPttActive && activeEventCount < EVENT_COUNT) {
    return SEQ_FORWARD;
  }

  if (!debouncedPttActive && activeEventCount > 0) {
    return SEQ_REVERSE;
  }

  return SEQ_IDLE;
}


unsigned long getInitialForwardDelay()
{
  // From idle, Event1 activates immediately.
  // If re-keying while one or more events are still active, wait the normal
  // forward delay before activating the next event.
  if (activeEventCount == 0) {
    return 0;
  }

  return getForwardDelayFromCurrentCount(activeEventCount);
}


unsigned long getInitialReverseDelay()
{
  // On PTT release, the highest active event deactivates immediately.
  return 0;
}


void stepForward(unsigned long now)
{
  if (activeEventCount >= EVENT_COUNT) {
    currentDirection = SEQ_IDLE;
    return;
  }

  setActiveEventCount(activeEventCount + 1);

  if (activeEventCount >= EVENT_COUNT) {
    currentDirection = SEQ_IDLE;
    currentStepDelayMs = 0;
    return;
  }

  sequenceTimerStartedAt = now;
  currentStepDelayMs = getForwardDelayFromCurrentCount(activeEventCount);
}


void stepReverse(unsigned long now)
{
  if (activeEventCount == 0) {
    currentDirection = SEQ_IDLE;
    return;
  }

  const byte eventTurnedOff = activeEventCount;

  setActiveEventCount(activeEventCount - 1);

  if (activeEventCount == 0) {
    currentDirection = SEQ_IDLE;
    currentStepDelayMs = 0;
    return;
  }

  sequenceTimerStartedAt = now;
  currentStepDelayMs = getReverseDelayAfterEventOff(eventTurnedOff);
}


void setActiveEventCount(byte newActiveEventCount)
{
  if (newActiveEventCount > EVENT_COUNT) {
    newActiveEventCount = EVENT_COUNT;
  }

  if (newActiveEventCount == activeEventCount) {
    return;
  }

  const byte oldActiveEventCount = activeEventCount;
  activeEventCount = newActiveEventCount;

  applyEventOutputs();

  if (newActiveEventCount > oldActiveEventCount) {
    // One event has just turned on.
    debugEventChange(newActiveEventCount, true);
  } else {
    // One event has just turned off.
    debugEventChange(oldActiveEventCount, false);
  }
}


void applyEventOutputs()
{
  for (byte i = 0; i < EVENT_COUNT; i++) {
    if (i < activeEventCount) {
      digitalWrite(EVENT_PINS[i], EVENT_ACTIVE_STATE);
    } else {
      digitalWrite(EVENT_PINS[i], EVENT_INACTIVE_STATE);
    }
  }
}


// -----------------------------------------------------------------------------
// Delay lookup helpers
// -----------------------------------------------------------------------------

unsigned long getForwardDelayFromCurrentCount(byte currentCount)
{
  // Returns the delay before moving from currentCount active events
  // to currentCount + 1 active events.

  switch (currentCount) {
    case 0:
      return 0;

    case 1:
      return TX_DELAY_EVENT1_TO_EVENT2_MS;

    case 2:
      return TX_DELAY_EVENT2_TO_EVENT3_MS;

    case 3:
      return TX_DELAY_EVENT3_TO_EVENT4_MS;

    default:
      return 0;
  }
}


unsigned long getReverseDelayAfterEventOff(byte eventNumberJustTurnedOff)
{
  // Returns the delay after one event turns off and before the next lower
  // event turns off.

  switch (eventNumberJustTurnedOff) {
    case 4:
      return RX_DELAY_EVENT4_TO_EVENT3_MS;

    case 3:
      return RX_DELAY_EVENT3_TO_EVENT2_MS;

    case 2:
      return RX_DELAY_EVENT2_TO_EVENT1_MS;

    default:
      return 0;
  }
}