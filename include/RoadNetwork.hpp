#ifndef ROAD_NETWORK_HPP
#define ROAD_NETWORK_HPP

#include <map>
#include <memory>
#include <string>
#include <vector>
#include "Intersection.hpp"
#include "Street.hpp"

// The city as a directed graph: intersections are nodes, streets are edges.
class RoadNetwork {
private:
    std::vector<std::unique_ptr<Street>> streets;
    std::vector<std::unique_ptr<Intersection>> intersections;

    // Fast lookup: intersection name -> index
    std::map<std::string, size_t> nodeIndex;

public:
    RoadNetwork() = default;

    void addStreet(std::unique_ptr<Street> street);
    void addIntersection(std::unique_ptr<Intersection> intersection);

    Street* getStreet(size_t index) const;
    Intersection* getIntersection(size_t index) const;
    Intersection* getIntersectionByName(const std::string& name) const;

    size_t getIntersectionCount() const { return intersections.size(); }

    // Dijkstra shortest path (closed streets are skipped)
    std::vector<Street*> shortestPath(const std::string& from, const std::string& to) const;

    // --- Road closures ---
    // Closes/reopens a street in both directions (e.g. "S3" => S3 and S3_rev).
    // A closure is refused if it would split the map (an intersection or a
    // barrier would become unreachable). Returns false + the reason in `reason`.
    bool setClosed(const std::string& streetName, bool closed, std::string& reason);
    bool isClosed(const std::string& streetName) const;
    std::vector<std::string> getClosedStreets() const; // base names, e.g. {"S3"}
    void reopenAll();

    // Checks that every intersection can be reached using only open streets.
    // If not, `isolated` receives the intersections that were cut off.
    bool isConnected(std::vector<std::string>* isolated = nullptr) const;
};

#endif // ROAD_NETWORK_HPP
