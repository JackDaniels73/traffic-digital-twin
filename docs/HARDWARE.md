# Hardware

The physical side of the project: a city of six LED streets on breadboards, two traffic lights and two servo barriers, all driven by an Arduino Nano that takes orders from the PC over USB.

<p align="center">
  <img src="images/finished-top.jpg" alt="The finished diorama, top view" width="420">
</p>

- [Components](#components)
- [Wiring](#wiring)
- [Serial protocol](#serial-protocol)
- [Map and LED layout](#map-and-led-layout)
- [Build log](#build-log)

---

## Components

| Part | Qty | Used for |
|---|---|---|
| Arduino Nano (ATmega328P, CH340 USB) | 1 | Receives commands from the PC, drives everything |
| 74HC595 shift register | 6 | One per street, 8 LEDs each, all chained on 3 pins |
| Yellow LEDs | 48 | The vehicles (6 streets x 8) |
| Red + green LEDs | 2 + 2 | Traffic lights at I1 and I4 |
| 220 Ω resistors | 52 | One per LED |
| SG90 micro servo | 2 | Barriers B1 and B2 |
| Breadboards | 6 + small ones | One per street, plus small boards for the lights, servos and Nano |
| External 5 V power supply | 1 | Powers the LEDs, shift registers and servos |
| Jumper wire, USB cable | - | Connections, PC link |

> **Power:** the LEDs and servos are **not** powered from the Arduino's 5 V pin. Servos draw current spikes that can reset the board. They run from an external 5 V supply, and **all grounds are connected together** (supply, Arduino, shift registers, servos).

---

## Wiring

### Arduino pins

| Pin | Connected to |
|---|---|
| D4 | Data (DS, pin 14) of the **first** 74HC595 |
| D5 | Clock (SHCP, pin 11) of **all** six 74HC595 |
| D6 | Latch (STCP, pin 12) of **all** six 74HC595 |
| D7 / D8 | Traffic light 1 (I1): green / red |
| D9 / D10 | Traffic light 2 (I4): green / red |
| D11 | Servo signal, barrier B1 |
| D12 | Servo signal, barrier B2 |
| USB | PC (`/dev/ttyUSB0`) |

### The shift register chain

Six 74HC595 chips are daisy-chained, so **48 LEDs need only 3 Arduino pins**:

- Clock and latch are shared by all six chips.
- Data goes into chip 1. Each chip's serial output (Q7S, pin 9) feeds the data input of the next one.
- On every chip, OE (pin 13) is tied to GND (outputs always on) and MR (pin 10) to 5 V (never reset).
- Each output drives one LED through a 220 Ω resistor.

Chip 1 drives street S1, chip 2 drives S2, and so on up to S6. The Arduino keeps one byte per street and shifts all six out whenever an LED changes, last chip first.

### Two quirks the software handles

- **Outputs start at Q1.** On each strip the LEDs are wired to Q1…Q7 and then Q0. The Arduino maps logical LED `i` to bit `(i + 1) % 8`, so the PC can count LEDs 0–7 in order.
- **Two strips are mounted backwards.** S1 and S2 run in the opposite direction to the others on the board. The engine flips their LED order, so a vehicle always moves the right way.

### Barriers

| Servo wire | Connected to |
|---|---|
| Orange (signal) | D11 (B1) / D12 (B2) |
| Red (VCC) | External 5 V |
| Brown (GND) | Common ground |

0° = closed, 90° = open. A barrier opens when a vehicle is in the first 10 % of the street leaving it (entering the map) or in the last 10 % of the street leading to it (leaving the map).

---

## Serial protocol

The PC sends one ASCII command per line at **9600 baud, 8N1**. Communication is one-way (PC → Arduino).

| Command | Example | Meaning |
|---|---|---|
| `L<street>,<led>,<0/1>` | `L4,3,1` | Street 4 (S5), LED 3 on |
| `B<barrier>,<0/1>` | `B1,1` | Open barrier B1 |
| `T<light>,<R/G>` | `T2,G` | Traffic light 2 (I4) to green |

Only changes are sent: the engine keeps the last state it transmitted and compares against it every tick. Opening the serial port resets the Arduino, so the app waits 2 seconds after connecting before it sends anything.

---

## Map and LED layout

```
  B1 --[S1]-- I1 --[S2]-- I2
               |           |
             [S5]        [S3]
               |           |
  B2 --[S6]-- I4 --[S4]-- I3
```

| Street | Connects | Shift register | Simulated length / speed limit |
|---|---|---|---|
| S1 | I1 – B1 | 1 | 1000 m, 50 km/h |
| S2 | I2 – I1 | 2 | 1500 m, 60 km/h |
| S3 | I2 – I3 | 3 | 1000 m, 50 km/h |
| S4 | I3 – I4 | 4 | 1500 m, 60 km/h |
| S5 | I4 – I1 | 5 | 2000 m, 70 km/h |
| S6 | I4 – B2 | 6 | 1000 m, 50 km/h |

The lengths and limits only exist in the simulation (they drive Dijkstra and vehicle speed). Physically, every street is 8 LEDs.

---

## Build log

**1. One street.** A single breadboard with a 74HC595 and 8 LEDs: the building block repeated six times.

<img src="images/build-1-one-segment.jpg" alt="A single street segment" width="380">

**2. The layout.** Six streets arranged into the city, with the traffic lights at the two middle intersections and the servo barriers at the entrances.

<img src="images/build-2-layout.jpg" alt="All six streets laid out" width="380">

**3. First working model.** Everything wired and running, with long jumper wires across the middle of the city.

<img src="images/build-3-first-working-model.jpg" alt="The first working model" width="560">

**4. Cable management.** Wiring moved to the outer edges, short wires pressed flat, the Arduino moved to the edge of the board, and everything fixed on one base with room for the laptop.

<img src="images/build-4-cable-management.jpg" alt="After cable management" width="380">

**5. The city.** Paper buildings, a park in the middle block and a parking lot between the barriers turn the circuit into a city.

<img src="images/finished-top.jpg" alt="The finished city" width="380">

**6. Running with the dashboard.**

<img src="images/hero.jpg" alt="The diorama running next to the terminal dashboard" width="560">
