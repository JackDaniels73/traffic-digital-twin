#ifndef TRUCK_HPP
#define TRUCK_HPP

#include "Vehicle.hpp"

class Truck : public Vehicle {
public:
    Truck(const std::string& id, double maxSpeed = 40.0);
    double travelTime(double streetLength, double streetSpeedLimit) const override;
    std::string intersectionBehavior() const override;
    std::string getType() const override { return "Truck"; }
    int getLedLength() const override { return 3; }
};

#endif // TRUCK_HPP
