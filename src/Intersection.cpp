#include "Intersection.hpp"

Intersection::Intersection(const std::string& name) : name(name) {}

std::string Intersection::getName() const {
    return name;
}

void Intersection::vehicleEnters(const Vehicle& vehicle) {
    notify(vehicle.getId() + " entered " + name + " (" + vehicle.intersectionBehavior() + ")");
}

void Intersection::vehicleExits(const Vehicle& vehicle) {
    notify(vehicle.getId() + " left the map through barrier " + name);
}
