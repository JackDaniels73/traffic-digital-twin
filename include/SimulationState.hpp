#ifndef SIMULATION_STATE_HPP
#define SIMULATION_STATE_HPP

#include <string>
#include <vector>

// Simulation modes
enum class SimulationMode {
    Normal,   // up to 2 vehicles, entering from opposite sides, road closures allowed
    RushHour  // up to 3 vehicles, frequent entries, no road closures
};

// One vehicle on the diorama, as the dashboard sees it
struct VehicleView {
    char tag;                 // 'A', 'B', 'C' - short label shown on the map
    std::string id;           // e.g. "CAR-3"
    std::string type;         // e.g. "Car"
    std::string street;       // current street, e.g. "S3_rev"
    int progress;             // 0..100 (%) along the current street
    std::string next;         // intersection it is driving towards
    std::string exit;         // barrier it will leave through
    std::string waitingAt;    // intersection where it waits at a red light ("" = moving)
};

// Snapshot of the whole simulation, built by SimulationEngine every frame and
// drawn by the Dashboard. The dashboard never touches the simulation objects
// directly, it only receives this copy (no shared state between threads).
struct SimulationState {
    SimulationMode mode = SimulationMode::Normal;
    double speed = 1.0;
    bool paused = false;

    bool arduinoConnected = false;
    std::string port;

    bool lightI1Green = false;
    bool lightI4Green = false;
    bool barrier1Open = false;
    bool barrier2Open = false;

    std::vector<std::string> closedStreets;   // e.g. {"S3"}
    std::vector<VehicleView> vehicles;

    size_t vehiclesWaiting = 0;
    int vehiclesCompleted = 0;
};

#endif // SIMULATION_STATE_HPP
