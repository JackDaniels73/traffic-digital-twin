#ifndef DASHBOARD_HPP
#define DASHBOARD_HPP

#include <deque>
#include <mutex>
#include <string>
#include "Observer.hpp"
#include "SimulationState.hpp"

// Live terminal dashboard: the city map (oriented like the physical diorama),
// the vehicles currently driving, traffic lights, barriers and the most
// recent events.
//
// It is an IObserver: it receives the important events (vehicles entering
// and leaving, reroutes, road closures, mode changes...) and shows the last
// few of them. The full history goes to traffic_log.txt through the Logger.
// The screen is redrawn periodically by SimulationEngine via render().
class Dashboard : public IObserver {
private:
    std::deque<std::string> events;
    std::mutex mtx;
    unsigned long frame = 0;
    bool firstFrame = true;

    static constexpr size_t MAX_EVENTS = 9;

public:
    Dashboard() = default;
    ~Dashboard() override;

    void update(const std::string& message) override;
    void render(const SimulationState& state);
};

#endif // DASHBOARD_HPP
