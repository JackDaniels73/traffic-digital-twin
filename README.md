# Traffic Digital Twin

**A hardware-in-the-loop traffic simulation: a C++ engine drives a physical city diorama of 48 LEDs, two traffic lights and two servo barriers over USB serial, in real time.**

[![Build & Test](https://github.com/JackDaniels73/traffic-digital-twin/actions/workflows/build.yml/badge.svg)](https://github.com/JackDaniels73/traffic-digital-twin/actions/workflows/build.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)
![Arduino](https://img.shields.io/badge/Arduino-Nano-00979D)
![License: MIT](https://img.shields.io/badge/license-MIT-green)

<p align="center">
  <img src="docs/images/demo.gif" alt="Demo: closing road S3 from the keyboard; its LEDs blink and a truck reroutes around it" width="720">
</p>

<p align="center">
  <img src="docs/images/hero.jpg" alt="The finished diorama with the live terminal dashboard" width="720">
</p>

Vehicles are simulated in software and shown on the diorama as moving lights: a motorcycle is 1 LED, a car 2, a truck 3. The PC decides everything (routes, traffic lights, barriers); the Arduino only displays it. A live terminal dashboard mirrors the physical model, and you can close roads from the keyboard and watch vehicles find another way around.

---

## Features

- **Real-time simulation** on its own thread (100 ms tick), with an adjustable speed.
- **Shortest-path routing (Dijkstra)** over a directed graph of 4 intersections, 2 barriers and 6 two-way streets.
- **Live road closures**: press `1`–`6` to close a street. Its LEDs blink, and vehicles already on the map **reroute instantly**. A closure that would cut part of the city off is refused, with the reason shown.
- **Two modes**
  - **Normal**: up to 2 vehicles, always entering from opposite barriers so they meet in the middle. Road closures enabled.
  - **Rush Hour**: up to 3 vehicles, more frequent entries, no closures.
- **Traffic lights** at I1 and I4. Vehicles stop on red and move on when it turns green.
- **Barriers** (servos) open automatically when a vehicle enters or leaves the map.
- **Live terminal dashboard**: a map oriented like the diorama, vehicle table, lights, barriers and recent events, with no external UI library.
- **Offline mode**: without the Arduino, the full simulation still runs on screen.
- **Unit tests + CI**: routing, closures and rerouting are tested on every push.

---

## How it works

```mermaid
flowchart LR
    K[Keyboard] --> E
    subgraph PC["PC (C++17)"]
        E[SimulationEngine<br/>100 ms tick] --> R[RoadNetwork<br/>Dijkstra]
        E --> D[Dashboard<br/>terminal UI]
        E --> L[Logger<br/>traffic_log.txt]
        E --> H[SerialHardwareBridge]
    end
    H -- "USB serial, 9600 baud<br/>L / B / T commands" --> A[Arduino Nano]
    A --> S[6 x 74HC595<br/>48 street LEDs]
    A --> T[2 traffic lights]
    A --> V[2 SG90 servo barriers]
```

Every tick the engine reads keyboard commands, updates the traffic lights, moves the vehicles, works out which LEDs should be on and **sends only the LEDs that changed**, then redraws the dashboard. The Arduino is a "dumb display": it parses one-line commands and sets its outputs.

### The map

Seen from the laptop side, the dashboard and the diorama have the same orientation:

```
  B1 --[S1]-- I1 --[S2]-- I2
               |           |
             [S5]        [S3]
               |           |
  B2 --[S6]-- I4 --[S4]-- I3
```

`B1`/`B2` are the entry/exit barriers, `I1` and `I4` have traffic lights, and each street `S1`–`S6` is a strip of 8 LEDs driven by its own shift register.

More detail: **[Architecture](docs/ARCHITECTURE.md)** · **[Hardware & build log](docs/HARDWARE.md)**

---

## Quick start

**Requirements:** Linux, CMake ≥ 3.10, a C++17 compiler (g++/clang), and the Arduino IDE for the board.

**1. Flash the Arduino.** Open `hardware/arduino_controller/arduino_controller.ino` in the Arduino IDE and upload it. Close the Serial Monitor afterwards, since it keeps the port busy.

**2. Build**
```bash
git clone https://github.com/JackDaniels73/traffic-digital-twin.git
cd traffic-digital-twin
cmake -S . -B build
cmake --build build
```

**3. Run**
```bash
./build/TrafficSimApp             # live dashboard
./build/TrafficSimApp --classic   # plain scrolling log instead of the dashboard
ctest --test-dir build            # unit tests
```

The app connects to `/dev/ttyUSB0` (Arduino Nano clones with a CH340 chip). If your board shows up elsewhere, e.g. `/dev/ttyACM0`, change the port in `src/SimulationEngine.cpp`. Your user needs access to the port: `sudo usermod -aG dialout $USER`, then log out and back in. With no board connected, the app runs in offline mode.

### Controls

| Key | Action |
|---|---|
| `m` | Switch between Normal and Rush Hour |
| `1`–`6` | Close / reopen street S1–S6 (Normal mode) |
| `+` / `-` | Faster / slower simulation |
| `p` | Pause / resume |
| `q` | Quit |

---

## Project structure

```
traffic-digital-twin/
├── include/                 headers
├── src/
│   ├── main.cpp             setup, keyboard input, terminal handling
│   ├── SimulationEngine.cpp simulation loop, modes, closures, LEDs, barriers
│   ├── RoadNetwork.cpp      graph, Dijkstra, closures, connectivity check
│   ├── Dashboard.cpp        terminal UI
│   ├── HardwareBridge.cpp   serial communication with the Arduino
│   ├── DioramaMap.cpp       the city layout
│   ├── Vehicle / Car / Truck / Motorcycle
│   └── Street, Intersection, Logger
├── tests/main_tests.cpp     unit tests
├── hardware/arduino_controller/arduino_controller.ino
└── docs/                    architecture, hardware guide, photos
```

---

## From breadboard to city

| One street | First working model | Finished |
|---|---|---|
| <img src="docs/images/build-1-one-segment.jpg" width="220"> | <img src="docs/images/build-3-first-working-model.jpg" width="360"> | <img src="docs/images/finished-top.jpg" width="220"> |

Each street is one breadboard: a 74HC595 shift register driving 8 LEDs, wired with cut-to-length jumpers laid flat, then repeated six times to build the city. The buildings, park and parking lot are printed paper models. The full story, from a single LED strip to the finished city, is in the **[build log](docs/HARDWARE.md#build-log)**.

---

## Technical highlights

- **Keeping two devices in sync over a slow link.** At 9600 baud, resending all 48 LEDs every tick would flood the serial line. The engine remembers what it last sent and only transmits changes.
- **Thread safety without shared mutable state.** Keyboard input runs on the main thread, the simulation on its own. Commands go through a mutex-protected queue, and the dashboard only ever receives a snapshot of the state.
- **Safe road closures.** Before closing a street, the network checks that every intersection is still reachable (graph traversal over open streets). If not, the closure is rolled back and the reason reported.
- **Polymorphism doing real work.** Each vehicle type defines its own speed rules, its behaviour at intersections and its physical length in LEDs. The engine only works with `Vehicle`.
- **Mapping logic to messy hardware.** Two LED strips are mounted the other way round, and the shift registers' outputs start at Q1, not Q0. Both are handled in one place, so the simulation code stays clean.

## Ideas for the future

- Choose the serial port from the command line (`--port /dev/ttyACM0`)
- Sensors on the diorama feeding data back to the simulation
- A custom PCB instead of breadboards
- Traffic lights at every intersection, and more vehicle types

---

## License

[MIT](LICENSE) © 2026 Daniel Ureche
