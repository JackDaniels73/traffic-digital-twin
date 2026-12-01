#include "Street.hpp"

Street::Street(const std::string& name, const std::string& from, const std::string& to,
               double length, double speedLimit)
    : name(name), from(from), to(to), length(length), speedLimit(speedLimit), closed(false) {}

std::string Street::getName() const { return name; }
std::string Street::getFrom() const { return from; }
std::string Street::getTo() const { return to; }
double Street::getLength() const { return length; }
double Street::getSpeedLimit() const { return speedLimit; }

double Street::getCost() const {
    // Edge cost = travel time (distance / speed)
    return length / speedLimit;
}
