#include "Car.hpp"
#include <algorithm>

Car::Car(const std::string& id, double maxSpeed) : Vehicle(id, maxSpeed) {}

double Car::travelTime(double streetLength, double streetSpeedLimit) const {
    double speed = std::min(maxSpeed, streetSpeedLimit);
    if (speed <= 0.0) return 999999.0;
    return streetLength / speed;
}

std::string Car::intersectionBehavior() const {
    return "slows down and yields when needed";
}
