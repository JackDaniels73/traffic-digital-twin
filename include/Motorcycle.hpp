#ifndef MOTORCYCLE_HPP
#define MOTORCYCLE_HPP

#include "Vehicle.hpp"

class Motorcycle : public Vehicle {
public:
    Motorcycle(const std::string& id, double maxSpeed = 80.0);
    double travelTime(double streetLength, double streetSpeedLimit) const override;
    std::string intersectionBehavior() const override;
    std::string getType() const override { return "Motorcycle"; }
    int getLedLength() const override { return 1; }
};

#endif // MOTORCYCLE_HPP
