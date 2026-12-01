#ifndef INTERSECTION_HPP
#define INTERSECTION_HPP

#include <string>
#include "Observer.hpp"
#include "Vehicle.hpp"

// A node of the road graph: an intersection (I1..I4) or a barrier (B1, B2).
// It is a Subject: vehicles passing through are reported to its observers.
class Intersection : public Subject {
private:
    std::string name;

public:
    explicit Intersection(const std::string& name);

    std::string getName() const;
    void vehicleEnters(const Vehicle& vehicle);
    void vehicleExits(const Vehicle& vehicle);
};

#endif // INTERSECTION_HPP
