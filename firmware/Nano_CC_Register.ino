/*
  MOD Control Chain controller for Arduino Nano (ATmega328P)

  Device name: Nica Controller

  RS-485 / ISL83491:
    D0 / RX  <- RO
    D1 / TX  -> DI
    D2       -> DE (HIGH = transmit, LOW = receive)
    /RE      -> existing external control circuit

  Controls (switch inputs are active LOW, INPUT_PULLUP):
    A: D3 switch, D4 LED
    B: D5 switch, D6 LED
    C: D7 switch, D8 LED
    D: D11 switch, D12 LED
    T: D9 switch, D10 LED
    EXP: A0 analog expression input

  LEDs use the same active-LOW wiring convention as the proven v2 D12 LED.
  OLED is intentionally not initialized or used to save flash/RAM.

  Actuator IDs are created in this order: A=0, B=1, C=2, D=3, T=4, EXP=5.
  Each switch is a MOMENTARY actuator with TOGGLE/TRIGGER support.
  Snapshot final build: actuators A/B/C/D additionally advertise OPTIONS; T remains unchanged.
  EXP is a CONTINUOUS actuator.
*/

#include <Arduino.h>
#include <EEPROM.h>
#include "src/control_chain.h"
#include "src/timer.h"

static const uint8_t RS485_DE_PIN = 2;
static const uint8_t STATUS_LED_PIN = LED_BUILTIN;
static const uint8_t DEBOUNCE_MS = 25;
static const uint8_t SWITCH_COUNT = 5;
static const uint8_t EXP_ACTUATOR_ID = 5;

// Expression calibration is stored in Nano EEPROM starting at address 0.
static const uint32_t EXP_CAL_MAGIC = 0x4E494341UL; // "NICA"
static const uint16_t EXP_CAL_MIN_SPAN = 10;       // reject accidental/no-travel calibration
struct ExpressionCalibration {
  uint32_t magic;
  uint16_t minValue;
  uint16_t maxValue;
};
static uint16_t expCalMin = 0;
static uint16_t expCalMax = 1023;
static bool calibrationMode = false;
static uint16_t calibrationMin = 1023;
static uint16_t calibrationMax = 0;
static bool calibrationArmed = false;
static bool calibrationLastRaw = HIGH;
static bool calibrationStableRaw = HIGH;
static uint32_t calibrationLastChange = 0;

static const uint8_t switchPins[SWITCH_COUNT] = {3, 5, 7, 11, 9};
static const uint8_t ledPins[SWITCH_COUNT] = {4, 6, 8, 12, 10};
static const char *switchNames[SWITCH_COUNT] = {"A", "B", "C", "D", "T"};

static float switchValues[SWITCH_COUNT] = {0, 0, 0, 0, 0};
static float expValue = 0.0f;

static bool switchAssigned[SWITCH_COUNT] = {false, false, false, false, false};
static float switchHostValue[SWITCH_COUNT] = {0, 0, 0, 0, 0};
// Only the midpoint of the host range is needed to drive the LED, so the
// min/max pair is folded into one array to save SRAM.
static float switchHostMid[SWITCH_COUNT] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
static bool switchHostValueValid[SWITCH_COUNT] = {false, false, false, false, false};
static bool expAssigned = false;

static bool lastRawSwitch[SWITCH_COUNT] = {HIGH, HIGH, HIGH, HIGH, HIGH};
static bool stableRawSwitch[SWITCH_COUNT] = {HIGH, HIGH, HIGH, HIGH, HIGH};
static uint32_t lastDebounceTime[SWITCH_COUNT] = {0, 0, 0, 0, 0};

static bool anyControlAssigned(void) {
  if (expAssigned) return true;
  for (uint8_t i = 0; i < SWITCH_COUNT; ++i) {
    if (switchAssigned[i]) return true;
  }
  return false;
}

static void updateSwitchLed(uint8_t index) {
  bool on = false;
  if (index < SWITCH_COUNT && switchAssigned[index] && switchHostValueValid[index]) {
    on = switchHostValue[index] > switchHostMid[index];
  }
  if (index < SWITCH_COUNT) {
    digitalWrite(ledPins[index], on ? LOW : HIGH); // active-LOW LED
  }
}

static void clearAssignments(void) {
  expAssigned = false;
  for (uint8_t i = 0; i < SWITCH_COUNT; ++i) {
    switchAssigned[i] = false;
    switchHostValueValid[i] = false;
    switchHostValue[i] = 0.0f;
    digitalWrite(ledPins[i], HIGH);
  }
}

static int switchIndexFromActuatorId(int actuatorId) {
  if (actuatorId >= 0 && actuatorId < SWITCH_COUNT) return actuatorId;
  return -1;
}

// cc-slave one-shot timer implementation (time unit: microseconds).
static void (*ccTimerCallback)(void) = nullptr;
static volatile bool ccTimerPending = false;
static uint32_t ccTimerDeadline = 0;

extern "C" void timer_init(void (*callback)(void)) {
  ccTimerCallback = callback;
  ccTimerPending = false;
}

extern "C" void timer_set(uint32_t time_us) {
  noInterrupts();
  ccTimerDeadline = micros() + time_us;
  ccTimerPending = true;
  interrupts();
}

extern "C" void delay_init(void) {}

extern "C" void delay_us(uint32_t time_us) {
  while (time_us > 16000UL) {
    delayMicroseconds(16000);
    time_us -= 16000UL;
  }
  if (time_us) delayMicroseconds((unsigned int)time_us);
}

extern "C" void delay_ms(uint32_t time_ms) {
  while (time_ms--) delay(1);
}

static void serialResponse(void *arg) {
  cc_data_t *packet = (cc_data_t *)arg;
  if (!packet || !packet->data || packet->size == 0) return;

  digitalWrite(RS485_DE_PIN, HIGH);
  delayMicroseconds(2);
  Serial.write(packet->data, packet->size);
  Serial.flush();
  delayMicroseconds(2);
  digitalWrite(RS485_DE_PIN, LOW);
}

static void controlChainEvent(void *arg) {
  cc_event_t *event = (cc_event_t *)arg;
  if (!event) return;

  if (event->id == CC_EV_ASSIGNMENT) {
    cc_assignment_t *assignment = (cc_assignment_t *)event->data;
    if (!assignment) return;

    int index = switchIndexFromActuatorId(assignment->actuator_id);
    if (index >= 0) {
      switchAssigned[index] = true;
      switchHostValue[index] = assignment->value;
      switchHostMid[index] = (assignment->min + assignment->max) * 0.5f;
      switchHostValueValid[index] = true;
      updateSwitchLed((uint8_t)index);
    } else if (assignment->actuator_id == EXP_ACTUATOR_ID) {
      expAssigned = true;
    }
  }
  else if (event->id == CC_EV_UNASSIGNMENT) {
    // cc-slave passes actuator_id (not assignment_id) for this event.
    int *actuatorId = (int *)event->data;
    if (actuatorId) {
      int index = switchIndexFromActuatorId(*actuatorId);
      if (index >= 0) {
        switchAssigned[index] = false;
        switchHostValueValid[index] = false;
        updateSwitchLed((uint8_t)index);
      } else if (*actuatorId == EXP_ACTUATOR_ID) {
        expAssigned = false;
      }
    }
  }
  else if (event->id == CC_EV_MASTER_RESETED) {
    clearAssignments();
  }
  else if (event->id == CC_EV_UPDATE || event->id == CC_EV_HOST_UPDATE) {
    /*
     * Both event sources carry the current cc_assignment_t value:
     * - CC_EV_UPDATE: a local Nano control changed its assignment.
     * - CC_EV_HOST_UPDATE: MOD host sent CC_CMD_SET_VALUE (web UI or other control).
     */
    cc_assignment_t *assignment = (cc_assignment_t *)event->data;
    if (!assignment) return;

    int index = switchIndexFromActuatorId(assignment->actuator_id);
    if (index >= 0 && switchAssigned[index]) {
      switchHostValue[index] = assignment->value;
      switchHostMid[index] = (assignment->min + assignment->max) * 0.5f;
      switchHostValueValid[index] = true;
      updateSwitchLed((uint8_t)index);
    }
  }
}

static void createDevice(void) {
  cc_device_t *device = cc_device_new(
      "Nica Controller",
      "https://github.com/Kiwooky/cc-stompbox");
  if (!device) return;

  // Create switch actuators first so their IDs match A/B/C/D/T = 0/1/2/3/4.
  for (uint8_t i = 0; i < SWITCH_COUNT; ++i) {
    cc_actuator_config_t switchConfig;
    switchConfig.type = CC_ACTUATOR_MOMENTARY;
    switchConfig.name = switchNames[i];
    switchConfig.value = &switchValues[i];
    switchConfig.min = 0.0f;
    switchConfig.max = 1.0f;
    switchConfig.supported_modes = CC_MODE_TOGGLE | CC_MODE_TRIGGER;
    // MOD Snapshot: A/B/C/D (IDs 0-3) support Options; T (ID 4) remains unchanged.
    if (i < 4) switchConfig.supported_modes |= CC_MODE_OPTIONS;
    switchConfig.max_assignments = 1;

    cc_actuator_t *actuator = cc_actuator_new(&switchConfig);
    if (actuator) cc_device_actuator_add(device, actuator);
  }

  // EXP is actuator ID 5 and reports a normalized continuous value (0.0..1.0).
  cc_actuator_config_t expConfig;
  expConfig.type = CC_ACTUATOR_CONTINUOUS;
  expConfig.name = "EXP";
  expConfig.value = &expValue;
  expConfig.min = 0.0f;
  expConfig.max = 1.0f;
  expConfig.supported_modes = CC_MODE_REAL | CC_MODE_INTEGER;
  expConfig.max_assignments = 1;
  cc_actuator_t *expActuator = cc_actuator_new(&expConfig);
  if (expActuator) cc_device_actuator_add(device, expActuator);
}

static void loadExpressionCalibration(void) {
  ExpressionCalibration saved;
  EEPROM.get(0, saved);
  if (saved.magic == EXP_CAL_MAGIC &&
      saved.minValue < saved.maxValue &&
      (uint16_t)(saved.maxValue - saved.minValue) >= EXP_CAL_MIN_SPAN) {
    expCalMin = saved.minValue;
    expCalMax = saved.maxValue;
  } else {
    // First boot or invalid EEPROM data: retain the full ADC range.
    expCalMin = 0;
    expCalMax = 1023;
  }
}

static bool saveExpressionCalibration(void) {
  if (calibrationMin >= calibrationMax ||
      (uint16_t)(calibrationMax - calibrationMin) < EXP_CAL_MIN_SPAN) {
    return false;
  }

  ExpressionCalibration saved;
  saved.magic = EXP_CAL_MAGIC;
  saved.minValue = calibrationMin;
  saved.maxValue = calibrationMax;
  EEPROM.put(0, saved);

  expCalMin = calibrationMin;
  expCalMax = calibrationMax;
  return true;
}

static void startExpressionCalibration(void) {
  calibrationMode = true;
  calibrationMin = 1023;
  calibrationMax = 0;
  calibrationArmed = false;
  calibrationLastRaw = digitalRead(9);
  calibrationStableRaw = calibrationLastRaw;
  calibrationLastChange = millis();
}

static void processExpressionCalibration(void) {
  uint16_t rawValue = (uint16_t)analogRead(A0);
  if (rawValue < calibrationMin) calibrationMin = rawValue;
  if (rawValue > calibrationMax) calibrationMax = rawValue;

  // The boot-time LOW is the entry condition. Require a release, then
  // a second debounced LOW press to save and leave calibration mode.
  bool rawSwitch = digitalRead(9);
  uint32_t now = millis();
  if (rawSwitch != calibrationLastRaw) {
    calibrationLastRaw = rawSwitch;
    calibrationLastChange = now;
  }

  if ((now - calibrationLastChange) >= DEBOUNCE_MS &&
      rawSwitch != calibrationStableRaw) {
    calibrationStableRaw = rawSwitch;
    if (calibrationStableRaw == HIGH) {
      calibrationArmed = true;
    } else if (calibrationArmed) {
      saveExpressionCalibration();
      calibrationMode = false;

      // Do not let the calibration-ending press become a T-switch event.
      stableRawSwitch[4] = LOW;
      lastRawSwitch[4] = LOW;
      lastDebounceTime[4] = now;
      switchValues[4] = 0.0f;
    }
  }
}

static void readExpression(void) {
  uint16_t rawValue = (uint16_t)analogRead(A0);
  if (rawValue <= expCalMin) {
    expValue = 0.0f;
  } else if (rawValue >= expCalMax) {
    expValue = 1.0f;
  } else {
    expValue = (float)(rawValue - expCalMin) /
               (float)(expCalMax - expCalMin);
  }
}

static void readSwitches(void) {
  uint32_t now = millis();
  for (uint8_t i = 0; i < SWITCH_COUNT; ++i) {
    if (calibrationMode && i == 4) continue; // D9 is reserved for calibration
    bool raw = digitalRead(switchPins[i]);

    if (raw != lastRawSwitch[i]) {
      lastRawSwitch[i] = raw;
      lastDebounceTime[i] = now;
    }

    if ((now - lastDebounceTime[i]) >= DEBOUNCE_MS && raw != stableRawSwitch[i]) {
      stableRawSwitch[i] = raw;
      switchValues[i] = (stableRawSwitch[i] == LOW) ? 1.0f : 0.0f;
    }
  }
}

void setup() {
  pinMode(RS485_DE_PIN, OUTPUT);
  digitalWrite(RS485_DE_PIN, LOW); // receive by default

  for (uint8_t i = 0; i < SWITCH_COUNT; ++i) {
    pinMode(switchPins[i], INPUT_PULLUP);
    pinMode(ledPins[i], OUTPUT);
    digitalWrite(ledPins[i], HIGH); // active-LOW LEDs off
  }

  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);

  loadExpressionCalibration();
  // D9 held LOW during power-up enters expression-pedal calibration.
  if (digitalRead(9) == LOW) {
    startExpressionCalibration();
  }

  // D0/D1 are dedicated to Control Chain RS-485. Do not use Serial Monitor.
  Serial.begin(115200);

  createDevice();
  cc_init(serialResponse, controlChainEvent);
}

void loop() {
  static uint8_t rxBuffer[32];
  uint8_t count = 0;

  while (Serial.available() && count < sizeof(rxBuffer)) {
    int c = Serial.read();
    if (c >= 0) rxBuffer[count++] = (uint8_t)c;
  }

  if (count) {
    cc_data_t received;
    received.data = rxBuffer;
    received.size = count;
    cc_parse(&received);
  }

  if (ccTimerPending && (int32_t)(micros() - ccTimerDeadline) >= 0) {
    noInterrupts();
    ccTimerPending = false;
    void (*callback)(void) = ccTimerCallback;
    interrupts();
    if (callback) callback();
  }

  if (calibrationMode) {
    processExpressionCalibration();
  } else {
    readExpression();
  }
  readSwitches();
  cc_process();

  // D13 is a local indication that at least one control is assigned.
  digitalWrite(STATUS_LED_PIN, anyControlAssigned() ? HIGH : LOW);
}
