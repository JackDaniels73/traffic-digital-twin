#include "RoadNetwork.hpp"
#include <algorithm>
#include <limits>
#include <queue>
#include <set>

void RoadNetwork::addStreet(std::unique_ptr<Street> street) {
    if (street) {
        streets.push_back(std::move(street));
    }
}

void RoadNetwork::addIntersection(std::unique_ptr<Intersection> intersection) {
    if (intersection) {
        nodeIndex[intersection->getName()] = intersections.size();
        intersections.push_back(std::move(intersection));
    }
}

Street* RoadNetwork::getStreet(size_t index) const {
    if (index < streets.size()) return streets[index].get();
    return nullptr;
}

Intersection* RoadNetwork::getIntersection(size_t index) const {
    if (index < intersections.size()) return intersections[index].get();
    return nullptr;
}

Intersection* RoadNetwork::getIntersectionByName(const std::string& name) const {
    auto it = nodeIndex.find(name);
    if (it != nodeIndex.end()) {
        return intersections[it->second].get();
    }
    return nullptr;
}

// Dijkstra's algorithm
std::vector<Street*> RoadNetwork::shortestPath(const std::string& from, const std::string& to) const {
    if (nodeIndex.find(from) == nodeIndex.end() || nodeIndex.find(to) == nodeIndex.end()) {
        return {}; // impossible route
    }

    std::map<std::string, double> distance;
    std::map<std::string, Street*> previous;
    for (const auto& i : intersections) {
        distance[i->getName()] = std::numeric_limits<double>::max();
    }
    distance[from] = 0.0;

    auto cmp = [&distance](const std::string& left, const std::string& right) {
        return distance[left] > distance[right];
    };
    std::priority_queue<std::string, std::vector<std::string>, decltype(cmp)> pq(cmp);
    pq.push(from);

    while (!pq.empty()) {
        std::string u = pq.top();
        pq.pop();

        if (u == to) break;

        // Relax every open street leaving `u`
        for (const auto& s : streets) {
            if (s->getFrom() == u && !s->isClosed()) {
                std::string v = s->getTo();
                double cost = s->getCost();

                if (distance[u] + cost < distance[v]) {
                    distance[v] = distance[u] + cost;
                    previous[v] = s.get();
                    pq.push(v);
                }
            }
        }
    }

    std::vector<Street*> path;
    std::string current = to;
    while (previous.find(current) != previous.end()) {
        Street* street = previous[current];
        path.push_back(street);
        current = street->getFrom();
    }

    std::reverse(path.begin(), path.end());
    return path;
}

// Base name of a street: "S3_rev" -> "S3"
static std::string baseName(const std::string& name) {
    auto pos = name.find("_rev");
    return (pos == std::string::npos) ? name : name.substr(0, pos);
}

bool RoadNetwork::setClosed(const std::string& streetName, bool closed, std::string& reason) {
    std::vector<Street*> affected;
    for (auto& s : streets) {
        if (baseName(s->getName()) == streetName) affected.push_back(s.get());
    }
    if (affected.empty()) {
        reason = "street " + streetName + " does not exist";
        return false;
    }

    std::vector<bool> previousState;
    for (auto* s : affected) { previousState.push_back(s->isClosed()); s->setClosed(closed); }

    if (closed) {
        std::vector<std::string> isolated;
        if (!isConnected(&isolated)) {
            // Undo: the closure would leave part of the city without access
            for (size_t k = 0; k < affected.size(); ++k) affected[k]->setClosed(previousState[k]);
            reason = "it would cut off ";
            for (size_t k = 0; k < isolated.size(); ++k) reason += (k ? ", " : "") + isolated[k];
            return false;
        }
    }
    return true;
}

bool RoadNetwork::isClosed(const std::string& streetName) const {
    for (const auto& s : streets) {
        if (baseName(s->getName()) == streetName && s->isClosed()) return true;
    }
    return false;
}

std::vector<std::string> RoadNetwork::getClosedStreets() const {
    std::set<std::string> result;
    for (const auto& s : streets) {
        if (s->isClosed()) result.insert(baseName(s->getName()));
    }
    return std::vector<std::string>(result.begin(), result.end());
}

void RoadNetwork::reopenAll() {
    for (auto& s : streets) s->setClosed(false);
}

bool RoadNetwork::isConnected(std::vector<std::string>* isolated) const {
    if (intersections.empty()) return true;

    // Graph traversal (DFS) over open streets, starting from the first node
    std::set<std::string> visited;
    std::vector<std::string> toVisit = { intersections.front()->getName() };
    visited.insert(toVisit.front());
    while (!toVisit.empty()) {
        std::string u = toVisit.back();
        toVisit.pop_back();
        for (const auto& s : streets) {
            if (!s->isClosed() && s->getFrom() == u && !visited.count(s->getTo())) {
                visited.insert(s->getTo());
                toVisit.push_back(s->getTo());
            }
        }
    }

    bool connected = true;
    for (const auto& i : intersections) {
        if (!visited.count(i->getName())) {
            connected = false;
            if (isolated) isolated->push_back(i->getName());
        }
    }
    return connected;
}
