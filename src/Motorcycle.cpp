#include "Motorcycle.hpp"
#include <algorithm>

Motorcycle::Motorcycle(const std::string& id, double maxSpeed) : Vehicle(id, maxSpeed) {}

double Motorcycle::travelTime(double streetLength, double streetSpeedLimit) const {
    // Motorcycles filter through traffic and keep a higher speed,
    // slightly above the posted limit (simulation only)
    double speed = std::min(maxSpeed, streetSpeedLimit * 1.1);
    if (speed <= 0.0) return 999999.0;
    return streetLength / speed;
}

std::string Motorcycle::intersectionBehavior() const {
    return "accelerates hard to go through first";
}
