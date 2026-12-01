#ifndef SIMULATION_ENGINE_HPP
#define SIMULATION_ENGINE_HPP

#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "Dashboard.hpp"
#include "HardwareBridge.hpp"
#include "Observer.hpp"
#include "RoadNetwork.hpp"
#include "SimulationState.hpp"
#include "Vehicle.hpp"

// The simulation engine. Runs on its own thread with a 100 ms tick.
//
// It is also a Subject (Observer pattern): important events (vehicles
// entering, road closures, mode changes...) are sent to every attached
// observer (Logger -> file/console, Dashboard -> "Recent events" panel).
class SimulationEngine : public Subject {
private:
    using Clock = std::chrono::steady_clock;

    RoadNetwork network;
    std::vector<std::unique_ptr<Vehicle>> activeVehicles;
    std::vector<std::unique_ptr<Vehicle>> waitingVehicles;
    std::unique_ptr<IHardwareBridge> hardware;
    Dashboard* dashboard = nullptr; // nullptr = classic mode (scrolling text)

    // Hardware state sent last time (only changes are sent)
    std::set<std::pair<int, int>> ledsOn;
    bool barrier1Open = false;
    bool barrier2Open = false;
    bool lightI1Red = false;
    bool lightI4Red = false;
    bool lightsInitialized = false;

    // Simulation state
    SimulationMode mode = SimulationMode::Normal;
    std::map<std::string, char> tags;                  // vehicle id -> 'A' / 'B' / 'C'
    std::map<std::string, int> lastPrintedLed;
    std::map<std::string, std::string> waitingAtLight; // vehicle id -> intersection with red light
    std::string lastEntry = "B2";                      // so the first vehicle enters at B1
    Clock::time_point lastEntryTime;
    Clock::time_point lastExitTime;
    int vehiclesCompleted = 0;
    unsigned long ticks = 0;

    // Keyboard commands (coming from the main thread)
    std::mutex commandsMutex;
    std::vector<char> commands;

    std::atomic<bool> running{false};
    std::atomic<bool> paused{false};
    std::atomic<double> speedMultiplier{3.0};
    std::thread simThread;

    // Pause after a vehicle leaves, so the barrier visibly closes first
    static constexpr int PAUSE_AFTER_EXIT_SEC = 2;
    // Minimum time between two entries, per mode
    static constexpr int ENTRY_GAP_NORMAL_SEC = 4;
    static constexpr int ENTRY_GAP_RUSH_SEC = 3;

    void simulationLoop();

    // Steps of one tick
    void processCommands();
    void updateTrafficLights();
    void tryAddVehicle(Clock::time_point now);
    void moveVehicles(double dt, Clock::time_point now, std::set<std::pair<int, int>>& leds);
    void addClosedRoadLeds(std::set<std::pair<int, int>>& leds) const;
    void sendLeds(const std::set<std::pair<int, int>>& leds);
    void updateBarriers();
    SimulationState buildState() const;

    // Commands
    void toggleMode();
    void toggleClosure(const std::string& street);
    void rerouteAfterClosure();

    // Helpers
    std::vector<Street*> planRoute(const std::string& start, const std::string& end) const;
    bool laneOccupied(const std::string& street) const;
    char freeTag() const;
    void event(const std::string& message);  // -> observers (Logger, Dashboard)
    void detail(const std::string& message); // classic mode only

    static int hardwareId(const std::string& streetName);
    static std::string opposite(const std::string& barrier) { return barrier == "B1" ? "B2" : "B1"; }

public:
    SimulationEngine();
    ~SimulationEngine();

    // Setup
    RoadNetwork& getNetwork() { return network; }
    void addVehicle(std::unique_ptr<Vehicle> v);
    void setDashboard(Dashboard* d);

    // Control
    void start();
    void stop();
    void setSpeed(double multiplier);

    // Keyboard command: 'p', 'm', '+', '-', '1'..'6'
    // Queued and executed by the simulation thread.
    void sendCommand(char c);
};

#endif // SIMULATION_ENGINE_HPP
