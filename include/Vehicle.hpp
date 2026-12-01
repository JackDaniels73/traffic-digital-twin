#ifndef VEHICLE_HPP
#define VEHICLE_HPP

#include "Street.hpp"
#include <string>
#include <vector>

// Abstract base class for everything that drives on the diorama.
// Subclasses (Car, Truck, Motorcycle) define how fast they drive, how they
// behave at intersections and how many LEDs they occupy.
class Vehicle {
protected:
  std::string id;
  double maxSpeed;
  std::vector<Street *> route;
  size_t routeIndex;
  double progressOnStreet; // from 0.0 to the length of the current street

public:
  Vehicle(const std::string &id, double maxSpeed)
      : id(id), maxSpeed(maxSpeed), routeIndex(0), progressOnStreet(0.0) {}
  virtual ~Vehicle() = default;

  virtual double travelTime(double streetLength, double streetSpeedLimit) const = 0;
  // How the vehicle behaves when entering an intersection (polymorphic)
  virtual std::string intersectionBehavior() const = 0;
  // Type name shown in the dashboard ("Car", "Truck", "Motorcycle")
  virtual std::string getType() const = 0;
  // How many LEDs the vehicle occupies on the diorama (its physical size)
  virtual int getLedLength() const = 0;

  std::string getId() const { return id; }
  double getMaxSpeed() const { return maxSpeed; }

  // --- Routing ---
  void setRoute(const std::vector<Street *> &newRoute) {
    route = newRoute;
    routeIndex = 0;
    progressOnStreet = 0.0;
  }

  std::vector<Street *> getRoute() const { return route; }

  Street *getCurrentStreet() const {
    if (routeIndex < route.size())
      return route[routeIndex];
    return nullptr;
  }

  double getProgressOnStreet() const { return progressOnStreet; }

  // Barrier the vehicle entered through (start of the first street)
  std::string getEntry() const {
    return route.empty() ? "" : route.front()->getFrom();
  }

  // Barrier the vehicle will exit through (end of the last street)
  std::string getFinalDestination() const {
    return route.empty() ? "" : route.back()->getTo();
  }

  // Streets left AFTER the current one
  std::vector<Street *> getRemainingRoute() const {
    if (routeIndex + 1 >= route.size())
      return {};
    return std::vector<Street *>(route.begin() + routeIndex + 1, route.end());
  }

  // Rerouting: keep the current street (the vehicle is already on it) and
  // replace everything after it with the new path.
  void replaceRemainingRoute(const std::vector<Street *> &rest) {
    if (routeIndex >= route.size())
      return;
    route.resize(routeIndex + 1);
    route.insert(route.end(), rest.begin(), rest.end());
  }

  // Advances the vehicle in time (dt = delta time in seconds).
  // Returns true if the vehicle finished its current street during this step
  // (i.e. it reached the intersection at the end of it).
  bool advance(double dt, double speedLimit) {
    if (routeIndex >= route.size())
      return false;

    Street *s = route[routeIndex];
    // The actual speed follows polymorphically from each type's travel time
    double speed = s->getLength() / travelTime(s->getLength(), speedLimit);

    progressOnStreet += (speed * dt);

    if (progressOnStreet >= s->getLength()) {
      progressOnStreet = 0.0;
      routeIndex++;
      return true; // passing through the intersection is handled by SimulationEngine
    }
    return false;
  }
};

#endif // VEHICLE_HPP
