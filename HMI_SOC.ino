/* ============================================================
   Project: EVision – Battery SOC Display (0–100%)
   MCU: Arduino Uno
   Display: DWIN 7" (DWG80480C070_04WTR)
   Baud Rate: 115200  (match with DGUS settings)
   Function: Measure 12 V battery SOC and send numeric value to VP 0x2000
   ============================================================ */

#include <SoftwareSerial.h>
const byte rxPin = 2;    // DWIN TX → Arduino RX
const byte txPin = 3;    // DWIN RX → Arduino TX
SoftwareSerial mySerial(rxPin, txPin);

/* ---- Battery Sense ---- */
const int BAT_PIN = A0;
const float R1 = 22000.0;
const float R2 = 10000.0;
const float k_div = R2 / (R1 + R2);
const float ADC_STEP = 5.0 / 1023.0;
const float ADC_TO_VOLT = ADC_STEP / k_div;

const int NUM_SAMPLES = 8;
const unsigned long SAMPLE_INTERVAL = 1000;
const int FLOAT_THRESHOLD = 8;      // ADC reading below → battery/disconnected
unsigned long lastSample = 0;

/* ---- DWIN Frame (VP 0x2000) ---- */
#define SOC_ADDR_HIGH 0x20
#define SOC_ADDR_LOW  0x00
unsigned char SOC_Frame[8] = {0x5A, 0xA5, 0x05, 0x82,
                              SOC_ADDR_HIGH, SOC_ADDR_LOW, 0x00, 0x00};

/* ============================================================
   SETUP
   ============================================================ */
void setup() {
  mySerial.begin(115200);
  pinMode(BAT_PIN, INPUT);   // A0 connected through divider + 100 kΩ pull-down to GND
}

/* ============================================================
   MAIN LOOP
   ============================================================ */
void loop() {
  if (millis() - lastSample < SAMPLE_INTERVAL) return;
  lastSample = millis();

  // --- Take multiple samples for stability ---
  long total = 0;
  for (int i = 0; i < NUM_SAMPLES; ++i) {
    total += analogRead(BAT_PIN);
    delay(2);
  }
  int rawAvg = total / NUM_SAMPLES;

  // --- Detect open/floating divider (pulled-down to ground) ---
  int soc = 0;
  if (rawAvg > FLOAT_THRESHOLD) {
    float vin = rawAvg * ADC_TO_VOLT;              // measured battery voltage
    soc = constrain(int(round((vin / 12.0) * 100.0)), 0, 100);
  }

  // --- Send SOC to DWIN VP 0x2000 ---
  SOC_Frame[6] = highByte(soc);
  SOC_Frame[7] = lowByte(soc);
  mySerial.write(SOC_Frame, 8);
}