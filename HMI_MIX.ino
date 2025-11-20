/* ============================================================
   EVision – EV HMI Control System
   Professor Structure + Fixed Right Indicator + Fast Relays
   ============================================================ */

#include <SoftwareSerial.h>

const byte rxPin = 2;    // DWIN TX → Arduino RX
const byte txPin = 3;    // DWIN RX → Arduino TX
SoftwareSerial mySerial(rxPin, txPin);

/* ---------------- PIN DEFINITIONS ---------------- */
int relayIgn  = 4;    // VP 5100
int relayFwd  = 5;    // VP 5200
int relayRev  = 6;    // VP 5300
int relayHead = 7;    // VP 5500
int leftInd   = 8;    // VP 5400
int rightInd  = 9;    // VP 5600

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

  // Active-LOW relays → start OFF
  digitalWrite(relayIgn,  HIGH);
  digitalWrite(relayFwd,  HIGH);
  digitalWrite(relayRev,  HIGH);
  digitalWrite(relayHead, HIGH);
  digitalWrite(leftInd,   LOW);
  digitalWrite(rightInd,  LOW);

  Serial.println("EVision System Ready");
}

/* ============================================================
   MAIN LOOP
   ============================================================ */
void loop() {

  Data_Arduino_to_Display();
  delay(50);

  Data_Display_to_Arduino();
  delay(80);

  handleIndicators();
}

/* ============================================================
   1. SEND SOC (Arduino → DWIN)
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
   2. READ TOUCH COMMANDS (DWIN → Arduino)
   ============================================================ */
void Data_Display_to_Arduino() {

  if (mySerial.available()) {

    for (int i = 0; i < 9; i++) {
      Buffer[i] = mySerial.read();
    }

    if (Buffer[0] != 0x5A) return;

    // Debug: VP code and value
    Serial.print("VP Code: "); Serial.print(Buffer[4], HEX);
    Serial.print(" | Value: "); Serial.println(Buffer[8]);

    switch (Buffer[4]) {

      /* ---------- IGNITION ---------- */
      case 0x51:
        digitalWrite(relayIgn, Buffer[8] == 1 ? LOW : HIGH);
        break;

      /* ---------- FORWARD ---------- */
      case 0x52:
        if (Buffer[8] == 1) {
          digitalWrite(relayFwd, LOW);
          digitalWrite(relayRev, HIGH);   // Disable reverse
        } else {
          digitalWrite(relayFwd, HIGH);
        }
        break;

      /* ---------- REVERSE ---------- */
      case 0x53:
        if (Buffer[8] == 1) {
          digitalWrite(relayRev, LOW);
          digitalWrite(relayFwd, HIGH);   // Disable forward
        } else {
          digitalWrite(relayRev, HIGH);
        }
        break;

      /* ---------- LEFT INDICATOR ---------- */
      
        case 0x54:   // VP 5400 – Left Indicator
          leftOn = (Buffer[8] == 1);
          if (leftOn) {
            // Turn Right Indicator OFF automatically
            rightOn = false;
            digitalWrite(rightInd, LOW);
          } else {
            digitalWrite(leftInd, LOW);
          }
          break;

      /* ---------- HEADLIGHT ---------- */
      case 0x55:
        digitalWrite(relayHead, Buffer[8] == 1 ? LOW : HIGH);
        break;

      /* ---------- RIGHT INDICATOR ---------- */

        case 0x56:   // VP 5600 – Right Indicator
          rightOn = (Buffer[8] == 1);
          if (rightOn) {
            // Turn Left Indicator OFF automatically
            leftOn = false;
            digitalWrite(leftInd, LOW);
          } else {
            digitalWrite(rightInd, LOW);
          }
          break;

      default:
        Serial.print("Unknown VP: "); Serial.println(Buffer[4], HEX);
        break;
    }
  }
}

/* ============================================================
   3. BLINK LOGIC (CONTINUOUS)
   ============================================================ */
void handleIndicators() {

  unsigned long now = millis();

  // Left blink
  if (leftOn && (now - prevLeft >= blinkInterval)) {
    prevLeft = now;
    digitalWrite(leftInd, !digitalRead(leftInd));
  }

  // Right blink
  if (rightOn && (now - prevRight >= blinkInterval)) {
    prevRight = now;
    digitalWrite(rightInd, !digitalRead(rightInd));
  }
}