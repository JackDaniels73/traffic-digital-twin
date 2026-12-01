# Architecture

How the C++ side is organised, what happens in one simulation tick, and why it is built the way it is.

- [Class overview](#class-overview)
- [One tick](#one-tick)
- [Simulation rules](#simulation-rules)
- [Design decisions](#design-decisions)
- [Tests](#tests)

---

## Class overview

```mermaid
classDiagram
    direction LR

    class Vehicle {
        <<abstract>>
        #id
        #maxSpeed
        #route : Street[]
        +travelTime(length, limit)* double
        +intersectionBehavior()* string
        +getType()* string
        +getLedLength()* int
        +advance(dt, limit) bool
        +replaceRemainingRoute(rest)
    }
    class Car
    class Truck
    class Motorcycle
    Vehicle <|-- Car
    Vehicle <|-- Truck
    Vehicle <|-- Motorcycle

    class IObserver {
        <<interface>>
        +update(message)*
    }
    class Subject {
        #observers
        +attach(observer)
        +detach(observer)
        +notify(message)
    }
    IObserver <|.. Logger
    IObserver <|.. Dashboard
    Subject <|-- Intersection
    Subject <|-- SimulationEngine

    class Street {
        -from, to
        -length, speedLimit
        -closed
        +getCost() double
    }
    class RoadNetwork {
        +shortestPath(from, to) Street[]
        +setClosed(street, closed, reason) bool
        +isConnected(isolated) bool
    }
    RoadNetwork *-- Street
    RoadNetwork *-- Intersection

    class IHardwareBridge {
        <<interface>>
        +setLed(street, led, on)*
        +setBarrier(id, open)*
        +setTrafficLight(id, color)*
    }
    IHardwareBridge <|.. SerialHardwareBridge

    class SimulationEngine {
        -activeVehicles
        -waitingVehicles
        +start()
        +stop()
        +sendCommand(key)
    }
    SimulationEngine *-- RoadNetwork
    SimulationEngine *-- IHardwareBridge
    SimulationEngine o-- Vehicle
    SimulationEngine ..> Dashboard : SimulationState snapshot
```

| Class | Responsibility |
|---|---|
| `Vehicle` → `Car`, `Truck`, `Motorcycle` | Speed rules, behaviour at intersections, size in LEDs (1 / 2 / 3), position along its route |
| `Street` | A one-way graph edge. Every road exists twice, e.g. `S3` and `S3_rev` |
| `Intersection` | A graph node (`I1`–`I4`, barriers `B1`/`B2`). Reports passing vehicles to its observers |
| `RoadNetwork` | Owns streets and intersections. Dijkstra, road closures, connectivity check |
| `DioramaMap` | Builds the city layout of the physical diorama |
| `SimulationEngine` | Simulation thread: vehicles, modes, traffic lights, barriers, LEDs, keyboard commands |
| `IHardwareBridge` / `SerialHardwareBridge` | Turns state changes into serial commands for the Arduino |
| `Dashboard` | Terminal UI, drawn from a `SimulationState` snapshot |
| `Logger` | Writes every event to `traffic_log.txt` (and the console in `--classic` mode) |

---

## One tick

The engine runs on its own thread with a **100 ms tick**:

```mermaid
flowchart TD
    A[Process queued keyboard commands] --> B{Paused?}
    B -- no --> C[Update traffic lights]
    C --> D[Let a new vehicle in, if the mode allows it]
    D --> E[Move vehicles, stop at red lights]
    E --> F[Compute which LEDs should be on<br/>vehicles + blinking closed roads]
    F --> G[Send only the LEDs that changed]
    G --> H[Open / close barriers]
    H --> I
    B -- yes --> I{Every 3rd tick}
    I -- yes --> J[Redraw dashboard from a state snapshot]
    I -- no --> K
    J --> K[Sleep 100 ms]
```

Simulated time per tick is the real elapsed time multiplied by the speed setting (`+`/`-`, from x0.5 to x20).

---

## Simulation rules

**Vehicles.** 15 vehicles (5 cars, 5 trucks, 5 motorcycles) wait in a queue. When one leaves the map it goes back to the end of the queue, so the simulation runs forever. Speeds come from each type's `travelTime()`:

| Type | Speed | LEDs |
|---|---|---|
| Car | its max speed, up to the street limit | 2 |
| Truck | at most 80 % of the street limit | 3 |
| Motorcycle | up to 110 % of the street limit | 1 |

**Entering the map.**
- *Normal:* at most 2 vehicles. The second always enters through the **opposite** barrier from the first, and the next entry alternates. At least 4 s between entries.
- *Rush Hour:* at most 3 vehicles, at least 3 s between entries, through whichever barrier is free.
- Always: a vehicle only enters when the first street after the barrier is empty (so LEDs never overlap), and at least 2 s after a vehicle has left (so the barrier visibly closes first).

**Routes.** Each vehicle drives from its barrier to the other one via a randomly chosen intersection, so routes vary. Both legs are Dijkstra shortest paths, with travel time (length / speed limit) as the edge cost. If the detour would force a U-turn (for example because a closure turned the chosen intersection into a dead end), the vehicle takes the direct shortest path instead.

**Traffic lights.** I1 and I4 alternate every 10 s, with I4 offset by 5 s. A vehicle stops when it is in the last 15 % of a street leading into a red intersection, or in the first 10 % of a street leaving it.

**Road closures (Normal mode).** Pressing `1`–`6` toggles a street, both directions:
1. The street is marked closed, and the network runs a graph traversal over the open streets.
2. If any intersection or barrier became unreachable, the closure is **rolled back** and the reason is reported (e.g. *"Cannot close S1: it would cut off B1"*).
3. Otherwise every vehicle whose remaining route uses the closed street gets a new route from the end of its current street. The street it is already on is kept.
4. The closed street's 8 LEDs blink (0.5 s on / 0.5 s off) until it is reopened. Switching to Rush Hour reopens everything.

---

## Design decisions

**Observer pattern for events.** `Intersection` and `SimulationEngine` are subjects; `Logger` and `Dashboard` are observers. The simulation never knows where its messages end up. The log file gets everything. The dashboard is only attached to the engine and the two barriers, so it shows the important events (entries, exits, reroutes, closures, mode changes) without one line per intersection per vehicle.

**A hardware interface.** The engine only talks to `IHardwareBridge`. The serial implementation falls back to an offline mode when no board is found, so the whole simulation can be developed and demonstrated without the diorama, and another output (a different board, a network link) could be added without touching the engine.

**Send differences, not state.** At 9600 baud the serial line carries roughly 960 bytes per second. Resending all 48 LEDs every tick would need about 3 KB/s. The engine keeps the set of LEDs it last turned on and only sends what changed, which is typically a handful of short commands per tick.

**Two threads, no shared mutable state.** The main thread only reads keys and pushes them into a mutex-protected queue. The simulation thread owns all simulation objects and processes the queue at the start of each tick. The dashboard gets a copied `SimulationState` snapshot, never live objects. On exit, `stop()` joins the thread before anything is destroyed.

**A terminal UI without libraries.** The dashboard is built from plain ANSI escape codes. Each frame is assembled in one string and written in a single call, with the cursor moved home instead of clearing the screen, so it doesn't flicker. Keyboard input uses the terminal's non-canonical mode, so keys work without Enter, and the original terminal settings are restored on exit, including on Ctrl+C.

**Hardware quirks handled in one place.** Strips mounted backwards (S1, S2) are flipped in the engine's LED mapping. The shift registers' Q1-first wiring is handled in the Arduino sketch. The rest of the code works with clean logical positions 0–7.

---

## Tests

`tests/main_tests.cpp` runs with `ctest`, and on every push through GitHub Actions. It covers:

- travel time per vehicle type
- Dijkstra: the default route (`S1_rev → S5_rev → S6`) and the detour when S5 is closed
- refused closures: S1 (would cut off B1), and a second ring road (would split the city)
- rerouting a vehicle mid-route while keeping its current street
