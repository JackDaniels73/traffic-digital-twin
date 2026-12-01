#ifndef DIORAMA_MAP_HPP
#define DIORAMA_MAP_HPP

#include "RoadNetwork.hpp"

// Builds the city of the physical diorama, seen from the laptop side:
//
//   B1 ---S1--- I1 ---S2--- I2
//                |           |
//               S5          S3
//                |           |
//   B2 ---S6--- I4 ---S4--- I3
//
// B1 and B2 are the entry/exit barriers. Every street exists in both
// directions: "Sx" and "Sx_rev".
void buildDioramaMap(RoadNetwork& network);

#endif // DIORAMA_MAP_HPP
