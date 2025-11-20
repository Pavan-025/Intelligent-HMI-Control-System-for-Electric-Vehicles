/* ============================================================
   Project: EVision – Electric Vehicle Intelligent HMI Control
   MCU: Arduino Uno
   Display: DWIN 7" (DWG80480C070_04WTR)
   Baud Rate: 115200 (same in DWIN)
   Relays: 4 Active-Low (Opto-isolated)
   Indicators: Continuous Blink Until OFF
   ============================================================ */

#include <SoftwareSerial.h>
const byte rxPin = 2;   // DWIN TX → Arduino RX
const byte txPin = 3;   // DWIN RX → Arduino TX
SoftwareSerial mySerial(rxPin, txPin);

unsigned char Buffer[9];

/* ---- Relay Pins ---- */
int relay1 = 4;   // Ignition (VP 0x5100)
int relay2 = 5;   // Forward  (VP 0x5200)
int relay3 = 6;   // Reverse  (VP 0x5300)
int relay4 = 7;   // Headlight (VP 0x5500)
int leftInd = 8;  // Left Indicator (VP 0x5400)
int rightInd = 9; // Right Indicator (VP 0x5600)

/* ---- Indicator Control ---- */
bool leftOn = false;
bool rightOn = false;
unsigned long previousMillisLeft = 0;
unsigned long previousMillisRight = 0;
const unsigned long blinkInterval = 500; // 0.5 sec blink

/* ---- Forward/Reverse State ---- */
bool forwardOn = false;
bool reverseOn = false;

/* ============================================================
   SETUP
   ============================================================ */
void setup() {
  Serial.begin(115200);
  mySerial.begin(115200);

  pinMode(relay1, OUTPUT);
  pinMode(relay2, OUTPUT);
  pinMode(relay3, OUTPUT);
  pinMode(relay4, OUTPUT);
  pinMode(leftInd, OUTPUT);
  pinMode(rightInd, OUTPUT);

  digitalWrite(relay1, HIGH);
  digitalWrite(relay2, HIGH);
  digitalWrite(relay3, HIGH);
  digitalWrite(relay4, HIGH);
  digitalWrite(leftInd, LOW);
  digitalWrite(rightInd, LOW);

  Serial.println("EVision System Initialized");
}

/* ============================================================
   MAIN LOOP
   ============================================================ */
void loop() {
  Data_Display_to_Arduino();
  handleIndicators();
}

/* ============================================================
   RECEIVE DATA FROM DWIN DISPLAY
   ============================================================ */
void Data_Display_to_Arduino() {
  if (mySerial.available() >= 9) {
    for (int i = 0; i <= 8; i++) {
      Buffer[i] = mySerial.read();
    }

    if (Buffer[0] == 0x5A && Buffer[1] == 0xA5) {
      switch (Buffer[4]) {

        case 0x51:   // VP 5100 – Ignition
          digitalWrite(relay1, Buffer[8] == 1 ? LOW : HIGH);
          break;

        case 0x52:   // VP 5200 – Forward
          forwardOn = (Buffer[8] == 1);
          if (forwardOn) {
            // Turn Forward ON
            digitalWrite(relay2, LOW);
            // Turn Reverse OFF automatically
            reverseOn = false;
            digitalWrite(relay3, HIGH);
          } else {
            digitalWrite(relay2, HIGH);
          }
          break;

        case 0x53:   // VP 5300 – Reverse
          reverseOn = (Buffer[8] == 1);
          if (reverseOn) {
            // Turn Reverse ON
            digitalWrite(relay3, LOW);
            // Turn Forward OFF automatically
            forwardOn = false;
            digitalWrite(relay2, HIGH);
          } else {
            digitalWrite(relay3, HIGH);
          }
          break;

        case 0x55:   // VP 5500 – Headlight
          digitalWrite(relay4, Buffer[8] == 1 ? LOW : HIGH);
          break;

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
          Serial.print("Unknown VP: ");
          Serial.println(Buffer[4], HEX);
          break;
      }
    }
  }
}

/* ============================================================
   FUNCTION: Handle Continuous Indicator Blink
   ============================================================ */
void handleIndicators() {
  unsigned long currentMillis = millis();

  // Left Indicator Blink
  if (leftOn && (currentMillis - previousMillisLeft >= blinkInterval)) {
    previousMillisLeft = currentMillis;
    digitalWrite(leftInd, !digitalRead(leftInd));
  }

  // Right Indicator Blink
  if (rightOn && (currentMillis - previousMillisRight >= blinkInterval)) {
    previousMillisRight = currentMillis;
    digitalWrite(rightInd, !digitalRead(rightInd));
  }
}
