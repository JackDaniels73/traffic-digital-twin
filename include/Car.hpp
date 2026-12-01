#ifndef CAR_HPP
#define CAR_HPP

#include "Vehicle.hpp"

class Car : public Vehicle {
public:
    Car(const std::string& id, double maxSpeed = 50.0);
    double travelTime(double streetLength, double streetSpeedLimit) const override;
    std::string intersectionBehavior() const override;
    std::string getType() const override { return "Car"; }
    int getLedLength() const override { return 2; }
};

#endif // CAR_HPP
