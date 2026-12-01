#ifndef STREET_HPP
#define STREET_HPP

#include <string>

// A one-way street (graph edge). Every physical road on the diorama exists
// twice: "S3" in one direction and "S3_rev" in the other.
class Street {
private:
    std::string name;
    std::string from;
    std::string to;
    double length;      // in meters
    double speedLimit;  // in km/h
    bool closed;        // road closed live from the keyboard

public:
    Street(const std::string& name, const std::string& from, const std::string& to,
           double length, double speedLimit);

    std::string getName() const;
    std::string getFrom() const;
    std::string getTo() const;
    double getLength() const;
    double getSpeedLimit() const;

    bool isClosed() const { return closed; }
    void setClosed(bool c) { closed = c; }

    double getCost() const; // used by Dijkstra: travel time (length / speed)
};

#endif // STREET_HPP
