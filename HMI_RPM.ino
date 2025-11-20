/* ============================================================
   EVision – RPM Measurement (A0 Analog Polling Version)
   Reference: Hall RPM Code (Your Professor Style)
   Output → DWIN VP 0x1000
   Update Interval = 1000 ms
   ============================================================ */

#include <SoftwareSerial.h>

const byte rxPin = 2;    // DWIN TX → Arduino RX
const byte txPin = 3;    // DWIN RX → Arduino TX
SoftwareSerial mySerial(rxPin, txPin);

/* ---------------- PIN DEFINITIONS ---------------- */
const int hallPin = A0;      // Hall sensor OUTPUT → A0
const int threshold = 500;   // Analog trigger threshold

/* ---------------- RPM VARIABLES ---------------- */
volatile int pulseCount = 0;
unsigned long previousMillis = 0;

const int interval = 1000;   // 1 second update
int rpm = 0;

/* ---------------- DWIN FRAME (VP 0x1000) ---------------- */
unsigned char RPM_Frame[8] = {
  0x5A, 0xA5, 0x05, 0x82,
  0x10, 0x00,   // VP 0x1000
  0x00, 0x00    // Data high, low
};

/* ============================================================
   SETUP
   ============================================================ */
void setup() {

  Serial.begin(115200);
  mySerial.begin(115200);

  pinMode(hallPin, INPUT);

  Serial.println("RPM System Ready (A0 Polling Mode)");
}

/* ============================================================
   MAIN LOOP
   ============================================================ */
void loop() {

  checkHallPulse();     // Poll sensor
  updateRPM();          // Update every 1 sec
}

/* ============================================================
   HALL SENSOR POLLING (A0)
   ============================================================ */
int lastState = 0;

void checkHallPulse() {
  int val = analogRead(hallPin);

  int state = (val > threshold) ? 1 : 0;

  // Rising edge detection
  if (state == 1 && lastState == 0) {
    pulseCount++;
  }

  lastState = state;
}

/* ============================================================
   UPDATE RPM EVERY 1 SECOND
   ============================================================ */
void updateRPM() {

  unsigned long currentMillis = millis();

  if (currentMillis - previousMillis >= interval) {

    previousMillis = currentMillis;

    rpm = pulseCount * 60;   // 1 pulse per rotation

    // ---- Print to Serial ----
    Serial.print("Pulses: ");
    Serial.print(pulseCount);
    Serial.print("  | RPM: ");
    Serial.println(rpm);

    // ---- Send to DWIN ----
    RPM_Frame[6] = highByte(rpm);
    RPM_Frame[7] = lowByte(rpm);

    mySerial.write(RPM_Frame, 8);

    pulseCount = 0;
  }
}
