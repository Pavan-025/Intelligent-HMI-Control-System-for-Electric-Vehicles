/* ============================================================
   EVision – Wheel Speed Measurement (Professor Format, A0 Polling)
   - Hall sensor on A0 (polled), send integer km/h to DWIN VP 0x1000
   - Update interval: 500 ms
   ============================================================ */

#include <SoftwareSerial.h>

/* ---------------- SERIAL DEFINITIONS ---------------- */
const byte rxPin = 2;     // DWIN TX → Arduino RX
const byte txPin = 3;     // DWIN RX → Arduino TX
SoftwareSerial mySerial(rxPin, txPin);

/* ---------------- PIN DEFINITIONS ---------------- */
const int hallPin = A0;    // Hall sensor connected to A0 (polled digital read)

/* ---------------- SPEED VARIABLES ---------------- */
volatile unsigned long pulseCount = 0;   // counted in polling code (not ISR)
int lastHallState = HIGH;                // last read state (digitalRead)
unsigned long lastDebounceMicros = 0;    // debounce timer (microseconds)
const unsigned long debounceMicros = 2000UL; // ignore pulses closer than 2 ms

unsigned long lastUpdate = 0;
const unsigned long sampleInterval = 500;   // 0.5 second window

// Wheel geometry (90/90-12 approximate)
const float wheelCircumference = 1.41;      // meters per rotation

/* ---------------- DWIN FRAME FOR SPEED ---------------- */
/* Frame: 5A A5 05 82 HH LL (VP high, VP low), data high, data low */
unsigned char Speed_Frame[8] = {
  0x5A, 0xA5, 0x05, 0x82,  // header
  0x10, 0x00,              // VP = 0x1000 (change if needed)
  0x00, 0x00               // data (high, low)
};

/* ============================================================
   SETUP
   ============================================================ */
void setup() {
  Serial.begin(115200);
  mySerial.begin(115200);

  // A0 used as digital input for hall module output
  // If your module has an internal pull-up, you can use INPUT.
  // Using INPUT_PULLUP is safe if the sensor output is open-collector or active-low.
  pinMode(hallPin, INPUT_PULLUP);

  // Initialize lastHallState
  lastHallState = digitalRead(hallPin);

  Serial.println("EVision Speed (A0 polled) Ready");
}

/* ============================================================
   MAIN LOOP
   ============================================================ */
void loop() {
  // 1) Poll sensor repeatedly to detect edges (non-blocking)
  pollHallSensor();

  // 2) At fixed interval calculate speed and send to DWIN
  unsigned long now = millis();
  if (now - lastUpdate >= sampleInterval) {
    lastUpdate = now;
    calculateAndSendSpeed();
  }
}

/* ============================================================
   FUNCTION: Poll Hall Sensor on A0 (edge detection + debounce)
   - Detects falling edge (HIGH -> LOW) as one pulse (magnet pass)
   - Works without hardware interrupts (for A0)
   ============================================================ */
void pollHallSensor() {
  // Read as digital (works for A0)
  int state = digitalRead(hallPin);
  unsigned long nowMicros = micros();

  // Detect change
  if (state != lastHallState) {
    // Simple debounce: accept new edge only if last edge was > debounceMicros ago
    if (nowMicros - lastDebounceMicros >= debounceMicros) {
      // We count one pulse on the falling edge (HIGH -> LOW).
      if (lastHallState == HIGH && state == LOW) {
        pulseCount++;
      }
      lastDebounceMicros = nowMicros;
    }
    lastHallState = state;
  }
}

/* ============================================================
   FUNCTION: Calculate speed from pulses in the interval and send to DWIN
   ============================================================ */
void calculateAndSendSpeed() {
  // Atomically capture and reset pulse count
  noInterrupts();
  unsigned long pulses = pulseCount;
  pulseCount = 0;
  interrupts();

  // pulses counted during sampleInterval (0.5 s)
  float secondsWindow = sampleInterval / 1000.0;  // 0.5
  float revPerSec = 0.0;
  if (secondsWindow > 0) revPerSec = pulses / secondsWindow;

  // linear speed (m/s) and km/h
  float mps = revPerSec * wheelCircumference;
  float kmh = mps * 3.6;

  // integer for DWIN (clamp to reasonable range)
  int speedInt = (int)constrain(round(kmh), 0, 32767);

  // Prepare DWIN frame (VP 0x1000)
  Speed_Frame[6] = highByte(speedInt);
  Speed_Frame[7] = lowByte(speedInt);

  // Send to DWIN
  mySerial.write(Speed_Frame, 8);

  // Debug output
  Serial.print("Pulses=");
  Serial.print(pulses);
  Serial.print("  Speed=");
  Serial.print(speedInt);
  Serial.println(" km/h");
}
