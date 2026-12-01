#include "DioramaMap.hpp"
#include <memory>

void buildDioramaMap(RoadNetwork& network) {
    for (const char* name : {"I1", "I2", "I3", "I4", "B1", "B2"}) {
        network.addIntersection(std::make_unique<Intersection>(name));
    }

    struct StreetDef { const char* name; const char* a; const char* b; double length; double limit; };
    const StreetDef streets[] = {
        {"S1", "I1", "B1", 1000.0, 50.0},
        {"S2", "I2", "I1", 1500.0, 60.0},
        {"S3", "I2", "I3", 1000.0, 50.0},
        {"S4", "I3", "I4", 1500.0, 60.0},
        {"S5", "I4", "I1", 2000.0, 70.0},
        {"S6", "I4", "B2", 1000.0, 50.0},
    };

    // Two-way streets (one edge per direction)
    for (const auto& s : streets) {
        network.addStreet(std::make_unique<Street>(s.name, s.a, s.b, s.length, s.limit));
        network.addStreet(std::make_unique<Street>(std::string(s.name) + "_rev", s.b, s.a, s.length, s.limit));
    }
}
