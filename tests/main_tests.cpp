#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#include "../include/Car.hpp"
#include "../include/DioramaMap.hpp"
#include "../include/Intersection.hpp"
#include "../include/Motorcycle.hpp"
#include "../include/RoadNetwork.hpp"
#include "../include/Street.hpp"
#include "../include/Truck.hpp"

// Floating point comparison helper
bool nearlyEqual(double a, double b, double epsilon = 0.001) {
    return std::abs(a - b) < epsilon;
}

void testTravelTime() {
    std::cout << "[Test] Running testTravelTime..." << std::endl;
    Car car("TEST-CAR", 100.0);
    Truck truck("TEST-TRUCK", 50.0);

    // Car: max speed 100, street limit 100
    assert(nearlyEqual(car.travelTime(1000.0, 100.0), 10.0)); // 1000 / 100 = 10 s

    // Truck: limited to 80% of the street limit (80), but its own max speed is 50,
    // so it drives at 50. Time: 1000 / 50 = 20 s.
    assert(nearlyEqual(truck.travelTime(1000.0, 100.0), 20.0));

    std::cout << "[Test] testTravelTime passed." << std::endl;
}

void testBasicObjects() {
    std::cout << "[Test] Running testBasicObjects..." << std::endl;
    // Street(name, from, to, length, speedLimit)
    Street s("Road", "I1", "I2", 500.0, 50.0);
    assert(s.getName() == "Road");
    assert(s.getFrom() == "I1");
    assert(s.getTo() == "I2");
    assert(nearlyEqual(s.getLength(), 500.0));

    Intersection i("Inter 1");
    assert(i.getName() == "Inter 1");

    std::cout << "[Test] testBasicObjects passed." << std::endl;
}

// A route as text, e.g. "S1_rev S5_rev S6"
std::string routeText(const std::vector<Street*>& r) {
    std::string t;
    for (auto* s : r) t += (t.empty() ? "" : " ") + s->getName();
    return t;
}

void testDijkstraAndDetour() {
    std::cout << "[Test] Running testDijkstraAndDetour..." << std::endl;
    RoadNetwork network;
    buildDioramaMap(network);

    // The fastest way from B1 to B2 goes through S5
    assert(routeText(network.shortestPath("B1", "B2")) == "S1_rev S5_rev S6");

    // With S5 closed, Dijkstra goes around through I2 and I3
    std::string reason;
    assert(network.setClosed("S5", true, reason));
    assert(network.isClosed("S5"));
    assert(routeText(network.shortestPath("B1", "B2")) == "S1_rev S2_rev S3 S4 S6");

    // Reopened => back to the original route
    assert(network.setClosed("S5", false, reason));
    assert(network.getClosedStreets().empty());
    assert(routeText(network.shortestPath("B1", "B2")) == "S1_rev S5_rev S6");

    std::cout << "[Test] testDijkstraAndDetour passed." << std::endl;
}

void testForbiddenClosures() {
    std::cout << "[Test] Running testForbiddenClosures..." << std::endl;
    RoadNetwork network;
    buildDioramaMap(network);
    std::string reason;

    // S1 is the only road to barrier B1 => the closure is refused
    assert(!network.setClosed("S1", true, reason));
    assert(reason.find("B1") != std::string::npos);
    assert(!network.isClosed("S1"));

    // One ring road can be closed, but a second one would split the city
    assert(network.setClosed("S3", true, reason));
    assert(!network.setClosed("S5", true, reason));
    assert(!network.isClosed("S5"));
    assert(network.isConnected());

    // Street that doesn't exist
    assert(!network.setClosed("S9", true, reason));

    std::cout << "[Test] testForbiddenClosures passed." << std::endl;
}

void testVehicleReroute() {
    std::cout << "[Test] Running testVehicleReroute..." << std::endl;
    RoadNetwork network;
    buildDioramaMap(network);

    Motorcycle m("TEST-MOTO", 80.0);
    m.setRoute(network.shortestPath("B1", "B2"));  // S1_rev S5_rev S6
    assert(m.getEntry() == "B1");
    assert(m.getFinalDestination() == "B2");
    assert(m.getLedLength() == 1);

    // Close S5 while the motorcycle is on S1_rev: the rest of the route is recomputed
    std::string reason;
    network.setClosed("S5", true, reason);
    m.replaceRemainingRoute(network.shortestPath("I1", "B2"));
    assert(routeText(m.getRoute()) == "S1_rev S2_rev S3 S4 S6");
    assert(m.getCurrentStreet()->getName() == "S1_rev"); // stays on its current street

    std::cout << "[Test] testVehicleReroute passed." << std::endl;
}

int main() {
    std::cout << "=== RUNNING UNIT TESTS ===" << std::endl;

    testTravelTime();
    testBasicObjects();
    testDijkstraAndDetour();
    testForbiddenClosures();
    testVehicleReroute();

    std::cout << "=== ALL TESTS PASSED ===" << std::endl;
    return 0;
}
