/* ============================================================
   EVision – EV HMI Control System
   Complete System:
   - Relays
   - Indicators (with blinking)
   - SOC
   - Wheel Speed (Hall Sensor on A1)
   - NO DELAYS ANYWHERE (fully non-blocking)
   ============================================================ */

#include <SoftwareSerial.h>

/* ---------------- SERIAL DEFINITIONS ---------------- */
const byte rxPin = 2;     // DWIN TX → Arduino RX
const byte txPin = 3;     // DWIN RX → Arduino TX
SoftwareSerial mySerial(rxPin, txPin);

/* ---------------- PIN DEFINITIONS ---------------- */
int relayIgn  = 4;
int relayFwd  = 5;
int relayRev  = 6;
int relayHead = 7;
int leftInd   = 8;
int rightInd  = 9;

/* ---------------- INDICATOR STATES ---------------- */
bool leftOn  = false;
bool rightOn = false;

unsigned long prevLeft  = 0;
unsigned long prevRight = 0;
const unsigned long blinkInterval = 500;

/* ---------------- BATTERY SOC ---------------- */
unsigned char SOC_Frame[8] = {0x5A,0xA5,0x05,0x82,0x20,0x00,0x00,0x00};

#define BAT_PIN A0
#define R1 100000.0
#define R2 10000.0
#define ADC_TO_V (5.0 / 1023.0 * (R1 + R2) / R2)
#define BATTERY_NOMINAL 12.0

/* ---------------- RX FRAME BUFFER ---------------- */
unsigned char Buffer[9];

/* ============================================================
   WHEEL SPEED (A1)
   ============================================================ */
const int hallPin = A1;     // hall sensor on A1

volatile unsigned long pulseCount = 0;
int lastHallState = HIGH;
unsigned long lastDebounceMicros = 0;
const unsigned long debounceMicros = 2000UL;

unsigned long lastSpeedUpdate = 0;
const unsigned long speedInterval = 500;

const float wheelCircumference = 1.41;

/* DWIN FRAME for Speed (VP = 0x1000) */
unsigned char Speed_Frame[8] = {
  0x5A, 0xA5, 0x05, 0x82,
  0x10, 0x00,
  0x00, 0x00
};

/* ============================================================
   NON-BLOCKING TIMERS FOR SOC + DISPLAY RX
   ============================================================ */
unsigned long lastSOCupdate = 0;
const unsigned long SOCinterval = 200;

unsigned long lastDisplayPoll = 0;
const unsigned long displayPollInterval = 20;

/* ============================================================
   SETUP
   ============================================================ */
void setup() {
  Serial.begin(115200);
  mySerial.begin(115200);

  pinMode(relayIgn,  OUTPUT);
  pinMode(relayFwd,  OUTPUT);
  pinMode(relayRev,  OUTPUT);
  pinMode(relayHead, OUTPUT);
  pinMode(leftInd,   OUTPUT);
  pinMode(rightInd,  OUTPUT);

  digitalWrite(relayIgn,  HIGH);
  digitalWrite(relayFwd,  HIGH);
  digitalWrite(relayRev,  HIGH);
  digitalWrite(relayHead, HIGH);
  digitalWrite(leftInd,   LOW);
  digitalWrite(rightInd,  LOW);

  pinMode(hallPin, INPUT_PULLUP);
  lastHallState = digitalRead(hallPin);

  Serial.println("EVision System Ready");
}

/* ============================================================
   MAIN LOOP  (100% NON-BLOCKING)
   ============================================================ */
void loop() {

  pollHallSensor();       // wheel speed polling
  handleIndicators();     // blink engine

  unsigned long now = millis();

  if (now - lastSOCupdate >= SOCinterval) {
    lastSOCupdate = now;
    Data_Arduino_to_Display();
  }

  if (now - lastDisplayPoll >= displayPollInterval) {
    lastDisplayPoll = now;
    Data_Display_to_Arduino();
  }

  if (now - lastSpeedUpdate >= speedInterval) {
    lastSpeedUpdate = now;
    calculateAndSendSpeed();
  }
}

/* ============================================================
   SEND SOC → DWIN
   ============================================================ */
void Data_Arduino_to_Display() {

  int raw = analogRead(BAT_PIN);
  float voltage = raw * ADC_TO_V;

  int soc = constrain((voltage / BATTERY_NOMINAL) * 100, 0, 100);

  SOC_Frame[6] = highByte(soc);
  SOC_Frame[7] = lowByte(soc);

  mySerial.write(SOC_Frame, 8);

  Serial.print("SOC = ");
  Serial.println(soc);

}

/* ============================================================
   READ COMMANDS FROM DWIN
   ============================================================ */
void Data_Display_to_Arduino() {

  if (mySerial.available() < 9) return;

  for (int i = 0; i < 9; i++) Buffer[i] = mySerial.read();

  if (Buffer[0] != 0x5A) return;

  Serial.print("VP Code: "); Serial.print(Buffer[4], HEX);
  Serial.print(" | Value: "); Serial.println(Buffer[8]);

  switch (Buffer[4]) {

    case 0x51:
      digitalWrite(relayIgn, Buffer[8] == 1 ? LOW : HIGH);
      break;

    case 0x52:
      if (Buffer[8] == 1) {
        digitalWrite(relayFwd, LOW);
        digitalWrite(relayRev, HIGH);
      } else digitalWrite(relayFwd, HIGH);
      break;

    case 0x53:
      if (Buffer[8] == 1) {
        digitalWrite(relayRev, LOW);
        digitalWrite(relayFwd, HIGH);
      } else digitalWrite(relayRev, HIGH);
      break;

    case 0x54:
      leftOn = (Buffer[8] == 1);
      if (leftOn) {
        rightOn = false;
        digitalWrite(rightInd, LOW);
      } else digitalWrite(leftInd, LOW);
      break;

    case 0x55:
      digitalWrite(relayHead, Buffer[8] == 1 ? LOW : HIGH);
      break;

    case 0x56:
      rightOn = (Buffer[8] == 1);
      if (rightOn) {
        leftOn = false;
        digitalWrite(leftInd, LOW);
      } else digitalWrite(rightInd, LOW);
      break;

    default:
      Serial.print("Unknown VP: "); 
      Serial.println(Buffer[4], HEX);
      break;
  }
}

/* ============================================================
   INDICATOR BLINK ENGINE
   ============================================================ */
void handleIndicators() {

  unsigned long now = millis();

  if (leftOn && (now - prevLeft >= blinkInterval)) {
    prevLeft = now;
    digitalWrite(leftInd, !digitalRead(leftInd));
  }

  if (rightOn && (now - prevRight >= blinkInterval)) {
    prevRight = now;
    digitalWrite(rightInd, !digitalRead(rightInd));
  }
}

/* ============================================================
   HALL SENSOR POLLING
   ============================================================ */
void pollHallSensor() {

  int state = digitalRead(hallPin);
  unsigned long nowMicros = micros();

  if (state != lastHallState) {

    if (nowMicros - lastDebounceMicros >= debounceMicros) {

      if (lastHallState == HIGH && state == LOW) {
        pulseCount++;
      }

      lastDebounceMicros = nowMicros;
    }
    lastHallState = state;
  }
}

/* ============================================================
   CALCULATE SPEED + SEND TO DWIN
   ============================================================ */
void calculateAndSendSpeed() {

  noInterrupts();
  unsigned long pulses = pulseCount;
  pulseCount = 0;
  interrupts();

  float revPerSec = pulses / (speedInterval / 1000.0);
  float kmh = revPerSec * wheelCircumference * 3.6;

  int speedInt = (int)constrain(round(kmh), 0, 32767);

  Speed_Frame[6] = highByte(speedInt);
  Speed_Frame[7] = lowByte(speedInt);

  mySerial.write(Speed_Frame, 8);

  Serial.print("Pulses=");
  Serial.print(pulses);
  Serial.print("  Speed=");
  Serial.print(speedInt);
  Serial.println(" km/h");
}
