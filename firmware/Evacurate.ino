/*
  Evacurate - Smart Emergency Exit System
  Firmware for the two-room prototype.

  This is the team's firmware, written by Omar Mohamed Abdelhakeem Wahba
  Neama and first published at:
    https://github.com/Omar-Mohamad/Evacurate
  It is included here unchanged so this repository builds on its own.
  Documentation, diagrams and the presentation pages in this repository
  are separate from it.

  ------------------------------------------------------------------
  SMART EMERGENCY EXIT - TWO ROOM VERSION
  Gas detection: both MQ-2 sensors active.
  Flame detection (BOTH DIGITAL):
    Room 1: sensor D0 -> Arduino D2 (HIGH = fire, LOW = clear).
    Room 2: sensor D0 -> Arduino D3 (HIGH = fire, LOW = clear).

  PIN MAP
    Room 1 MQ-2 AO       -> A0
    Room 2 MQ-2 AO       -> A1
    Room 1 flame D0      -> D2
    Room 2 flame D0      -> D3
    Green LEDs           -> D5 (each through its own 330 ohm resistor)
    Red LEDs             -> D6 (each through its own 330 ohm resistor)
    Active buzzer driver -> D8
    Servo A signal       -> D9
    Servo B signal       -> D10
    Reset button         -> A3 and GND (INPUT_PULLUP)
    LCD SDA/SCL          -> A4/A5, I2C address 0x27

  Both flame sensors use their DIGITAL (D0) outputs. Based on the
  behaviour confirmed during testing, HIGH means fire detected and LOW
  means clear for both modules. This is an educational prototype, not a
  certified life-safety system.
*/

#include <Wire.h>
#include <stdio.h>
#include <Servo.h>
#include <EEPROM.h>
#include <LiquidCrystal_I2C.h>

// -------------------- PIN ASSIGNMENTS --------------------
const byte MQ2_ROOM1_PIN = A0;
const byte MQ2_ROOM2_PIN = A1;

const byte ROOM1_FLAME_DIGITAL_PIN = 2;
const byte ROOM2_FLAME_DIGITAL_PIN = 3;

const byte GREEN_LED_PIN = 5;
const byte RED_LED_PIN   = 6;
const byte BUZZER_PIN    = 8;

const byte SERVO_A_PIN = 9;
const byte SERVO_B_PIN = 10;

const byte RESET_BUTTON_PIN = A3;

// -------------------- DETECTION SETTINGS --------------------
const int GAS_THRESHOLD = 400;
const byte GAS_CONFIRM_SAMPLES = 3;

const byte DIGITAL_FLAME_CONFIRM_SAMPLES = 2;

// MQ-2 startup stabilization. This is a short project startup delay,
// not the manufacturer's full preheat period for calibrated measurements.
const unsigned long MQ_WARMUP_MS = 30000UL;
const unsigned long SAMPLE_INTERVAL_MS = 200;
const unsigned long RESET_HOLD_MS = 1000UL;
const unsigned long CLEAR_REQUIRED_MS = 1000UL;

// -------------------- SERVO SETTINGS --------------------
const byte DOOR_CLOSED_ANGLE = 0;
const byte DOOR_OPEN_ANGLE = 90;

// -------------------- EEPROM SETTINGS --------------------
// Compatible with the two-room project's original state encoding:
// 0 = no alarm, 1 = gas alarm, 2 = fire alarm.
const int EEPROM_ROOM1_ADDRESS = 0;
const int EEPROM_ROOM2_ADDRESS = 1;
const int EEPROM_SIGNATURE_ADDRESS = 2;
const byte EEPROM_SIGNATURE = 0xA5;

const byte ALARM_NONE = 0;
const byte ALARM_GAS = 1;
const byte ALARM_FIRE = 2;

// -------------------- OBJECTS / STATE --------------------
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo doorA;
Servo doorB;

byte room1Alarm = ALARM_NONE;
byte room2Alarm = ALARM_NONE;

int room1GasReading = 0;
int room2GasReading = 0;
int room1FlameDigitalRaw = LOW;
int room2FlameDigitalRaw = LOW;

byte room1GasHighSamples = 0;
byte room2GasHighSamples = 0;
byte room1FlameSamples = 0;
byte room2FlameSamples = 0;

unsigned long bootTime = 0;
unsigned long lastSampleTime = 0;
unsigned long lastLcdTime = 0;

bool doorsAreOpen = true;
bool gasClearTiming = false;
unsigned long gasClearSince = 0;

bool resetWasPressed = false;
bool resetHandled = false;
unsigned long resetPressedSince = 0;

// -------------------- GENERAL HELPERS --------------------
bool anyAlarmActive() {
  return room1Alarm != ALARM_NONE || room2Alarm != ALARM_NONE;
}

bool anyFireAlarmActive() {
  return room1Alarm == ALARM_FIRE || room2Alarm == ALARM_FIRE;
}

const __FlashStringHelper* alarmName(byte alarm) {
  if (alarm == ALARM_FIRE) return F("FIRE");
  if (alarm == ALARM_GAS) return F("GAS");
  return F("NONE");
}

// -------------------- EEPROM --------------------
void saveAlarmState() {
  EEPROM.update(EEPROM_ROOM1_ADDRESS, room1Alarm);
  EEPROM.update(EEPROM_ROOM2_ADDRESS, room2Alarm);
  EEPROM.update(EEPROM_SIGNATURE_ADDRESS, EEPROM_SIGNATURE);

  Serial.print(F("EEPROM SAVED | Room 1: "));
  Serial.print(room1Alarm);
  Serial.print(F(" | Room 2: "));
  Serial.println(room2Alarm);
}

void loadAlarmState() {
  byte signature = EEPROM.read(EEPROM_SIGNATURE_ADDRESS);

  Serial.println(F("--- EEPROM STARTUP DIAGNOSTIC ---"));
  Serial.print(F("Signature: "));
  Serial.println(signature);

  if (signature != EEPROM_SIGNATURE) {
    room1Alarm = ALARM_NONE;
    room2Alarm = ALARM_NONE;
    Serial.println(F("EEPROM signature invalid - initializing alarm memory"));
    saveAlarmState();
    return;
  }

  byte storedRoom1 = EEPROM.read(EEPROM_ROOM1_ADDRESS);
  byte storedRoom2 = EEPROM.read(EEPROM_ROOM2_ADDRESS);

  Serial.print(F("Stored Room 1: "));
  Serial.println(storedRoom1);
  Serial.print(F("Stored Room 2: "));
  Serial.println(storedRoom2);

  room1Alarm = (storedRoom1 <= ALARM_FIRE) ? storedRoom1 : ALARM_NONE;
  room2Alarm = (storedRoom2 <= ALARM_FIRE) ? storedRoom2 : ALARM_NONE;

  Serial.println(F("EEPROM DATA LOADED"));

  if (storedRoom1 != room1Alarm || storedRoom2 != room2Alarm) {
    Serial.println(F("Invalid EEPROM values cleared"));
    saveAlarmState();
  }
}

// -------------------- LCD --------------------
void printLcdLine(byte row, const char *message) {
  lcd.setCursor(0, row);
  byte length = 0;

  while (length < 16 && message[length] != '\0') {
    lcd.print(message[length++]);
  }
  while (length < 16) {
    lcd.print(' ');
    length++;
  }
}

void updateLCD(unsigned long now) {
  if (now - lastLcdTime < 250) return;
  lastLcdTime = now;

  char line[17];

  if (anyFireAlarmActive()) {
    printLcdLine(0, "FIRE - EVACUATE");
  } else if (anyAlarmActive()) {
    printLcdLine(0, "GAS - EVACUATE");
  } else if (now - bootTime < MQ_WARMUP_MS) {
    printLcdLine(0, "SENSORS WARMING");
  } else {
    printLcdLine(0, "SYSTEM STATUS");
  }

  snprintf(line, sizeof(line), "R1:%s R2:%s",
           room1Alarm == ALARM_FIRE ? "FIRE" :
           (room1Alarm == ALARM_GAS ? "GAS" : "SAFE"),
           room2Alarm == ALARM_FIRE ? "FIRE" :
           (room2Alarm == ALARM_GAS ? "GAS" : "SAFE"));
  printLcdLine(1, line);
}

// -------------------- SENSOR READINGS --------------------
void readAllSensors() {
  room1GasReading = analogRead(MQ2_ROOM1_PIN);
  room2GasReading = analogRead(MQ2_ROOM2_PIN);

  room1FlameDigitalRaw = digitalRead(ROOM1_FLAME_DIGITAL_PIN);
  room2FlameDigitalRaw = digitalRead(ROOM2_FLAME_DIGITAL_PIN);
}

bool room1DigitalFlameDetected() {
  // REQUIRED POLARITY: HIGH = FIRE; LOW = CLEAR.
  return (room1FlameDigitalRaw == HIGH);
}

bool room2DigitalFlameDetected() {
  // REQUIRED POLARITY: HIGH = FIRE; LOW = CLEAR.
  return (room2FlameDigitalRaw == HIGH);
}

// -------------------- GAS DETECTION --------------------
void processGasDetection() {
  if (millis() - bootTime < MQ_WARMUP_MS) {
    room1GasHighSamples = 0;
    room2GasHighSamples = 0;
    return;
  }

  if (room1Alarm != ALARM_FIRE) {
    if (room1GasReading > GAS_THRESHOLD) {
      if (room1GasHighSamples < GAS_CONFIRM_SAMPLES) room1GasHighSamples++;
      if (room1GasHighSamples >= GAS_CONFIRM_SAMPLES &&
          room1Alarm != ALARM_GAS) {
        room1Alarm = ALARM_GAS;
        Serial.println(F("!!! GAS ALARM: ROOM 1 !!!"));
        saveAlarmState();
      }
    } else {
      room1GasHighSamples = 0;
    }
  }

  if (room2Alarm != ALARM_FIRE) {
    if (room2GasReading > GAS_THRESHOLD) {
      if (room2GasHighSamples < GAS_CONFIRM_SAMPLES) room2GasHighSamples++;
      if (room2GasHighSamples >= GAS_CONFIRM_SAMPLES &&
          room2Alarm != ALARM_GAS) {
        room2Alarm = ALARM_GAS;
        Serial.println(F("!!! GAS ALARM: ROOM 2 !!!"));
        saveAlarmState();
      }
    } else {
      room2GasHighSamples = 0;
    }
  }
}

// -------------------- FLAME DETECTION --------------------
void processFlameDetection() {
  // Room 1: digital D0 input. HIGH means fire detected on this module.
  if (room1Alarm != ALARM_FIRE) {
    if (digitalRead(ROOM1_FLAME_DIGITAL_PIN) == HIGH) {
      if (room1FlameSamples < DIGITAL_FLAME_CONFIRM_SAMPLES) {
        room1FlameSamples++;
      }
      if (room1FlameSamples >= DIGITAL_FLAME_CONFIRM_SAMPLES) {
        room1Alarm = ALARM_FIRE;
        Serial.println(F("!!! DIGITAL FLAME ALARM: ROOM 1 !!!"));
        saveAlarmState();
      }
    } else {
      room1FlameSamples = 0;
    }
  }

  // Room 2: digital D0 output connected to Arduino D3. HIGH means fire.
  if (room2Alarm != ALARM_FIRE) {
    if (digitalRead(ROOM2_FLAME_DIGITAL_PIN) == HIGH) {
      if (room2FlameSamples < DIGITAL_FLAME_CONFIRM_SAMPLES) {
        room2FlameSamples++;
      }
      if (room2FlameSamples >= DIGITAL_FLAME_CONFIRM_SAMPLES) {
        room2Alarm = ALARM_FIRE;
        Serial.println(F("!!! DIGITAL FLAME ALARM: ROOM 2 !!!"));
        saveAlarmState();
      }
    } else {
      room2FlameSamples = 0;
    }
  }
}

// -------------------- RESET CONDITIONS --------------------
void updateGasClearTimer(unsigned long now) {
  bool bothGasClear =
    room1GasReading <= GAS_THRESHOLD &&
    room2GasReading <= GAS_THRESHOLD;

  if (now - bootTime < MQ_WARMUP_MS || !bothGasClear) {
    gasClearTiming = false;
    gasClearSince = 0;
    return;
  }

  if (!gasClearTiming) {
    gasClearTiming = true;
    gasClearSince = now;
  }
}

void handleResetButton(unsigned long now) {
  bool pressed = (digitalRead(RESET_BUTTON_PIN) == LOW);

  if (pressed && !resetWasPressed) {
    resetWasPressed = true;
    resetHandled = false;
    resetPressedSince = now;
  }

  if (!pressed) {
    resetWasPressed = false;
    resetHandled = false;
    return;
  }

  if (resetHandled || now - resetPressedSince < RESET_HOLD_MS) return;

  bool sensorsClearLongEnough =
    gasClearTiming && (now - gasClearSince >= CLEAR_REQUIRED_MS);

  bool room1FlameClear = (digitalRead(ROOM1_FLAME_DIGITAL_PIN) == LOW);
  bool room2FlameClear = (digitalRead(ROOM2_FLAME_DIGITAL_PIN) == LOW);

  if (now - bootTime >= MQ_WARMUP_MS &&
      sensorsClearLongEnough &&
      room1FlameClear &&
      room2FlameClear) {
    room1Alarm = ALARM_NONE;
    room2Alarm = ALARM_NONE;
    room1GasHighSamples = 0;
    room2GasHighSamples = 0;
    room1FlameSamples = 0;
    room2FlameSamples = 0;

    saveAlarmState();
    Serial.println(F("RESET ACCEPTED - ALL ALARMS CLEARED"));
  } else {
    Serial.println(F("RESET BLOCKED - CHECK GAS/FLAME CLEAR CONDITIONS"));
  }

  resetHandled = true;
}

// -------------------- OUTPUTS --------------------
void updateDoorsAndLEDs(unsigned long now) {
  bool warmingUp = (now - bootTime < MQ_WARMUP_MS);
  bool alarmActive = anyAlarmActive();
  bool shouldOpenDoors = warmingUp || alarmActive;

  if (shouldOpenDoors != doorsAreOpen) {
    doorsAreOpen = shouldOpenDoors;
    byte angle = doorsAreOpen ? DOOR_OPEN_ANGLE : DOOR_CLOSED_ANGLE;
    doorA.write(angle);
    doorB.write(angle);

    Serial.print(F("DOORS: "));
    Serial.println(doorsAreOpen ? F("OPEN") : F("CLOSED"));
  }

  if (alarmActive || warmingUp) {
    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(RED_LED_PIN, HIGH);
  } else {
    digitalWrite(GREEN_LED_PIN, HIGH);
    digitalWrite(RED_LED_PIN, LOW);
  }
}

void updateBuzzer(unsigned long now) {
  if (!anyAlarmActive()) {
    digitalWrite(BUZZER_PIN, LOW);
    return;
  }

  bool buzzerOn;
  if (anyFireAlarmActive()) {
    // Fire alarm: faster pattern.
    buzzerOn = (now % 400UL) < 200UL;
  } else {
    // Gas alarm: 400 ms ON, 600 ms OFF.
    buzzerOn = (now % 1000UL) < 400UL;
  }
  digitalWrite(BUZZER_PIN, buzzerOn ? HIGH : LOW);
}

void printSerialStatus() {
  Serial.print(F("R1 MQ2: "));
  Serial.print(room1GasReading);
  Serial.print(F(" | R1 Flame D0: "));
  Serial.print(room1FlameDigitalRaw == HIGH ? F("HIGH/FIRE") : F("LOW/CLEAR"));
  Serial.print(F(" | R1 Alarm: "));
  Serial.print(alarmName(room1Alarm));

  Serial.print(F(" || R2 MQ2: "));
  Serial.print(room2GasReading);
  Serial.print(F(" | R2 Flame D0->D3: "));
  Serial.print(room2FlameDigitalRaw == HIGH ? F("HIGH/FIRE") : F("LOW/CLEAR"));
  Serial.print(F(" | R2 Alarm: "));
  Serial.println(alarmName(room2Alarm));
}

// -------------------- SETUP --------------------
void setup() {
  Serial.begin(9600);
  Wire.begin();

  pinMode(ROOM1_FLAME_DIGITAL_PIN, INPUT);
  pinMode(ROOM2_FLAME_DIGITAL_PIN, INPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RESET_BUTTON_PIN, INPUT_PULLUP);

  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, HIGH);
  digitalWrite(BUZZER_PIN, LOW);

  lcd.init();
  lcd.backlight();
  printLcdLine(0, "SMART EMERGENCY");
  printLcdLine(1, "EXIT STARTING");

  loadAlarmState();

  doorA.attach(SERVO_A_PIN);
  doorB.attach(SERVO_B_PIN);
  doorA.write(DOOR_OPEN_ANGLE);
  doorB.write(DOOR_OPEN_ANGLE);
  doorsAreOpen = true;

  bootTime = millis();
  lastSampleTime = bootTime;

  readAllSensors();

  Serial.println(F("SMART EMERGENCY EXIT - HIGH TRIGGERS FIRE (BOTH DIGITAL)"));
  Serial.println(F("Room 1 flame: sensor D0 -> D2 | HIGH = FIRE, LOW = CLEAR"));
  Serial.println(F("Room 2 flame: sensor D0 -> D3 | HIGH = FIRE, LOW = CLEAR"));
  Serial.print(F("Gas threshold: "));
  Serial.println(GAS_THRESHOLD);
  Serial.println(F("Both doors remain OPEN during MQ-2 warm-up."));
}

// -------------------- MAIN LOOP --------------------
void loop() {
  unsigned long now = millis();

  if (now - lastSampleTime >= SAMPLE_INTERVAL_MS) {
    lastSampleTime = now;

    readAllSensors();
    processGasDetection();
    processFlameDetection();
    updateGasClearTimer(now);
    printSerialStatus();
  }

  handleResetButton(now);
  updateDoorsAndLEDs(now);
  updateBuzzer(now);
  updateLCD(now);
}
