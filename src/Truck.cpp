#include "Truck.hpp"
#include <algorithm>

Truck::Truck(const std::string& id, double maxSpeed) : Vehicle(id, maxSpeed) {}

double Truck::travelTime(double streetLength, double streetSpeedLimit) const {
    // Trucks drive noticeably slower, even when the street allows more
    double speed = std::min(maxSpeed, streetSpeedLimit * 0.8);
    if (speed <= 0.0) return 999999.0;
    return streetLength / speed;
}

std::string Truck::intersectionBehavior() const {
    return "checks both ways and brakes slowly because of its weight";
}
