/*
  Arduino sketch: Traffic Diorama - "dumb display" client
  All the logic runs in the C++ app; the Arduino only executes the commands
  it receives over USB serial (9600 baud).

  Hardware:
  - 6x 74HC595 shift registers in a chain (48 LEDs, 8 per street).
    Bit mapping: Q1..Q7, Q0.
  - 2 traffic lights (red + green LED each), at I1 and I4.
  - 2x SG90 servo (entry/exit barriers B1 and B2).

  *** WARNING: do NOT power the LEDs/servos from the Arduino's 5V pin! ***
  *** Use an EXTERNAL 5V / 1A supply. All grounds (GND) must be common. ***

  Serial protocol (one command per line):
    L<street 0-5>,<led 0-7>,<0/1>   LED off/on
    B<barrier 1-2>,<0/1>            barrier closed/open
    T<light 1-2>,<R/G>              traffic light red/green
*/

#include <Servo.h>

// 74HC595 pins (shift registers for the street LEDs)
const int dataPin = 4;
const int clockPin = 5;
const int latchPin = 6;

// Traffic light pins (light 1 = I1, light 2 = I4)
const int light1Green = 7;
const int light1Red = 8;
const int light2Green = 9;
const int light2Red = 10;

// Servo pins (barriers B1, B2)
const int servo1Pin = 11;
const int servo2Pin = 12;

Servo barrier1;
Servo barrier2;

// Current state of the 6 shift registers (6 streets x 8 LEDs).
// streets[0] is the first street (IC1), streets[5] the last one (IC6).
byte streets[6] = {0, 0, 0, 0, 0, 0};

void setup() {
  Serial.begin(9600);

  pinMode(latchPin, OUTPUT);
  pinMode(clockPin, OUTPUT);
  pinMode(dataPin, OUTPUT);

  pinMode(light1Green, OUTPUT);
  pinMode(light1Red, OUTPUT);
  pinMode(light2Green, OUTPUT);
  pinMode(light2Red, OUTPUT);

  barrier1.attach(servo1Pin);
  barrier2.attach(servo2Pin);

  // Initial state: barriers down (0 degrees), lights red
  barrier1.write(0);
  barrier2.write(0);
  digitalWrite(light1Red, HIGH);
  digitalWrite(light2Red, HIGH);

  updateLEDs();
}

void loop() {
  // Read commands sent by the C++ app (LEDs, barriers, traffic lights)
  if (Serial.available() > 0) {
    String command = Serial.readStringUntil('\n');
    command.trim();

    // LED command: "L<street_0_5>,<led_0_7>,<state_0_1>"
    if (command.startsWith("L")) {
      int firstComma = command.indexOf(',');
      int secondComma = command.indexOf(',', firstComma + 1);

      if (firstComma > 0 && secondComma > 0) {
        int street = command.substring(1, firstComma).toInt();
        int led = command.substring(firstComma + 1, secondComma).toInt();
        int state = command.substring(secondComma + 1).toInt();

        if (street >= 0 && street < 6 && led >= 0 && led < 8) {
          // Bit mapping: Q1..Q7, Q0
          // Logical LED (0..7) -> hardware bit (1,2,3,4,5,6,7,0)
          int hardwareBit = (led + 1) % 8;

          if (state == 1) {
            bitSet(streets[street], hardwareBit);
          } else {
            bitClear(streets[street], hardwareBit);
          }
          updateLEDs();
        }
      }
    }
    // Barrier command: "B<barrier_1_2>,<state_0_1>"
    else if (command.startsWith("B")) {
      int comma = command.indexOf(',');
      if (comma > 0) {
        int barrier = command.substring(1, comma).toInt();
        int state = command.substring(comma + 1).toInt();

        int angle = (state == 1) ? 90 : 0; // 90 = open, 0 = closed
        if (barrier == 1) barrier1.write(angle);
        else if (barrier == 2) barrier2.write(angle);
      }
    }
    // Traffic light command: "T<light_1_2>,<R_G>"
    else if (command.startsWith("T")) {
      int comma = command.indexOf(',');
      if (comma > 0) {
        int light = command.substring(1, comma).toInt();
        String color = command.substring(comma + 1);

        if (light == 1) {
          digitalWrite(light1Green, (color == "G") ? HIGH : LOW);
          digitalWrite(light1Red, (color == "R") ? HIGH : LOW);
        } else if (light == 2) {
          digitalWrite(light2Green, (color == "G") ? HIGH : LOW);
          digitalWrite(light2Red, (color == "R") ? HIGH : LOW);
        }
      }
    }
  }
}

// Writes the 6 bytes to the 6 chained shift registers
void updateLEDs() {
  digitalWrite(latchPin, LOW);
  // Shift out in reverse order: the last IC (#6) must receive its byte first.
  for (int i = 5; i >= 0; i--) {
    shiftOut(dataPin, clockPin, MSBFIRST, streets[i]);
  }
  digitalWrite(latchPin, HIGH);
}
