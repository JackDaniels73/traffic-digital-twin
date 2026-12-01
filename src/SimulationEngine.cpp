#include "SimulationEngine.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iostream>

SimulationEngine::SimulationEngine()
    : lastEntryTime(Clock::now() - std::chrono::seconds(10)),
      lastExitTime(Clock::now() - std::chrono::seconds(10)) {
#ifdef __linux__
  hardware = std::make_unique<SerialHardwareBridge>("/dev/ttyUSB0");
#else
  hardware = std::make_unique<SerialHardwareBridge>("COM3");
#endif
}

SimulationEngine::~SimulationEngine() { stop(); }

void SimulationEngine::addVehicle(std::unique_ptr<Vehicle> v) {
  if (v)
    waitingVehicles.push_back(std::move(v));
}

void SimulationEngine::setDashboard(Dashboard *d) {
  dashboard = d;
  // With the dashboard on, serial commands are no longer printed
  hardware->setEcho(d == nullptr);
}

void SimulationEngine::start() {
  if (running)
    return;
  running = true;
  event("Engine started. Mode NORMAL. Hardware-in-the-loop active.");
  simThread = std::thread([this]() { this->simulationLoop(); });
}

void SimulationEngine::stop() {
  running = false;
  // Wait for the loop to finish before the engine (and its observers) are
  // destroyed, otherwise the thread could use objects that no longer exist.
  if (simThread.joinable())
    simThread.join();
}

void SimulationEngine::setSpeed(double m) {
  if (m > 0)
    speedMultiplier = m;
}

void SimulationEngine::sendCommand(char c) {
  std::lock_guard<std::mutex> lock(commandsMutex);
  commands.push_back(c);
}

void SimulationEngine::event(const std::string &message) { notify(message); }

void SimulationEngine::detail(const std::string &message) {
  if (!dashboard)
    std::cout << message << "\n";
}

// =============================================================================
// Main loop (simulation thread)
// =============================================================================
void SimulationEngine::simulationLoop() {
  auto lastTime = Clock::now();
  unsigned long frames = 0;

  while (running) {
    processCommands();

    auto now = Clock::now();
    if (!paused) {
      ++ticks;
      updateTrafficLights();

      std::chrono::duration<double> elapsed = now - lastTime;
      double dt = elapsed.count() * speedMultiplier; // simulated delta time

      tryAddVehicle(now);

      std::set<std::pair<int, int>> leds;
      moveVehicles(dt, now, leds);
      addClosedRoadLeds(leds);
      sendLeds(leds);
      updateBarriers();
    }
    lastTime = now;

    // The dashboard is redrawn every ~300 ms (also while paused)
    if (dashboard && (frames++ % 3 == 0))
      dashboard->render(buildState());

    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // 100 ms tick
  }
}

// =============================================================================
// Keyboard commands
// =============================================================================
void SimulationEngine::processCommands() {
  std::vector<char> pending;
  {
    std::lock_guard<std::mutex> lock(commandsMutex);
    pending.swap(commands);
  }

  for (char c : pending) {
    if (c == 'p') {
      paused = !paused;
      event(paused ? "Simulation PAUSED" : "Simulation RESUMED");
    } else if (c == '+' || c == '-') {
      double v = speedMultiplier;
      v = (c == '+') ? v * 1.5 : v / 1.5;
      v = std::max(0.5, std::min(20.0, v));
      setSpeed(v);
      char buf[48];
      std::snprintf(buf, sizeof(buf), "Simulation speed: x%.1f", v);
      event(buf);
    } else if (c == 'm') {
      toggleMode();
    } else if (c >= '1' && c <= '6') {
      toggleClosure(std::string("S") + c);
    }
  }
}

void SimulationEngine::toggleMode() {
  if (mode == SimulationMode::Normal) {
    mode = SimulationMode::RushHour;
    if (!network.getClosedStreets().empty()) {
      network.reopenAll();
      event("All closed roads reopened (Rush Hour)");
    }
    event("Mode changed: RUSH HOUR (up to 3 vehicles)");
  } else {
    mode = SimulationMode::Normal;
    event("Mode changed: NORMAL (up to 2 vehicles, from opposite sides)");
  }
}

void SimulationEngine::toggleClosure(const std::string &street) {
  if (mode == SimulationMode::RushHour) {
    event("Road closures are disabled in Rush Hour (press m for Normal)");
    return;
  }

  bool close = !network.isClosed(street);
  std::string reason;
  if (!network.setClosed(street, close, reason)) {
    event("Cannot close " + street + ": " + reason);
    return;
  }

  if (close) {
    event("Road CLOSED: " + street + " (its LEDs blink until it is reopened)");
    rerouteAfterClosure();
  } else {
    event("Road REOPENED: " + street);
  }
}

// Vehicles already on the map whose route used a freshly closed road get a
// new path (Dijkstra) from the next intersection. They still finish the
// street they are on, since they are already driving on it.
void SimulationEngine::rerouteAfterClosure() {
  for (auto &v : activeVehicles) {
    Street *current = v->getCurrentStreet();
    if (!current)
      continue;

    auto rest = v->getRemainingRoute();
    bool affected = std::any_of(rest.begin(), rest.end(),
                                [](Street *s) { return s->isClosed(); });
    if (!affected)
      continue;

    auto newPath = network.shortestPath(current->getTo(), v->getFinalDestination());
    if (newPath.empty())
      continue;

    v->replaceRemainingRoute(newPath);

    std::string text;
    for (size_t k = 0; k < newPath.size(); ++k)
      text += (k ? " -> " : "") + newPath[k]->getName();
    event(std::string("[") + tags[v->getId()] + "] " + v->getId() +
          " reroutes: " + text);
  }
}

// =============================================================================
// Traffic lights
// =============================================================================
void SimulationEngine::updateTrafficLights() {
  long seconds = std::chrono::duration_cast<std::chrono::seconds>(
                     Clock::now().time_since_epoch())
                     .count();
  bool redI1 = (seconds % 20) < 10;       // 10 s red, 10 s green
  bool redI4 = ((seconds + 5) % 20) < 10; // offset by 5 seconds

  if (!lightsInitialized || redI1 != lightI1Red)
    hardware->setTrafficLight(1, redI1 ? "R" : "G"); // light 1 = I1 (D7/D8)
  if (!lightsInitialized || redI4 != lightI4Red)
    hardware->setTrafficLight(2, redI4 ? "R" : "G"); // light 2 = I4 (D9/D10)

  lightI1Red = redI1;
  lightI4Red = redI4;
  lightsInitialized = true;
}

// =============================================================================
// Adding vehicles
// =============================================================================
//  NORMAL:    up to 2 vehicles. The second one always enters through the
//             OPPOSITE barrier, so they meet in the city and are easy to follow.
//  RUSH HOUR: up to 3 vehicles, more frequent entries, through any free barrier.
void SimulationEngine::tryAddVehicle(Clock::time_point now) {
  size_t maxVehicles = (mode == SimulationMode::Normal) ? 2 : 3;
  if (waitingVehicles.empty() || activeVehicles.size() >= maxVehicles)
    return;

  int entryGap = (mode == SimulationMode::Normal) ? ENTRY_GAP_NORMAL_SEC
                                                  : ENTRY_GAP_RUSH_SEC;
  if (now - lastEntryTime < std::chrono::seconds(entryGap))
    return;
  if (now - lastExitTime < std::chrono::seconds(PAUSE_AFTER_EXIT_SEC))
    return;

  std::vector<std::string> possibleEntries;
  if (mode == SimulationMode::Normal) {
    std::string start = activeVehicles.empty()
                            ? opposite(lastEntry)
                            : opposite(activeVehicles.front()->getEntry());
    possibleEntries = {start};
  } else {
    std::string first = (rand() % 2 == 0) ? "B1" : "B2";
    possibleEntries = {first, opposite(first)};
  }

  for (const auto &start : possibleEntries) {
    // Don't enter while the lane next to the barrier is busy (LEDs would overlap)
    if (laneOccupied(start == "B1" ? "S1" : "S6"))
      continue;

    // The exit must differ from the entry, otherwise the vehicle makes a U-turn
    std::string end = opposite(start);
    auto route = planRoute(start, end);
    if (route.empty())
      continue;

    auto v = std::move(waitingVehicles.front());
    waitingVehicles.erase(waitingVehicles.begin());
    v->setRoute(route);

    char tag = freeTag();
    tags[v->getId()] = tag;

    std::string text;
    for (size_t k = 0; k < route.size(); ++k)
      text += (k ? " -> " : "") + route[k]->getName();
    event(std::string("[") + tag + "] " + v->getId() + " enters at " + start +
          " | route: " + text);

    activeVehicles.push_back(std::move(v));
    lastEntry = start;
    lastEntryTime = now;
    return;
  }
}

// Route start -> random intersection -> end, so vehicles don't always drive
// the same path. If the detour would cause a U-turn (e.g. the chosen
// intersection became a dead end because of a closure), use the direct
// shortest path instead.
std::vector<Street *> SimulationEngine::planRoute(const std::string &start,
                                                  const std::string &end) const {
  const std::string intersections[] = {"I1", "I2", "I3", "I4"};
  std::string via = intersections[rand() % 4];

  auto first = network.shortestPath(start, via);
  auto second = network.shortestPath(via, end);

  bool uTurn = !first.empty() && !second.empty() &&
               second.front()->getTo() == first.back()->getFrom();
  if (first.empty() || second.empty() || uTurn)
    return network.shortestPath(start, end);

  first.insert(first.end(), second.begin(), second.end());
  return first;
}

bool SimulationEngine::laneOccupied(const std::string &street) const {
  for (const auto &v : activeVehicles) {
    Street *s = v->getCurrentStreet();
    if (s && hardwareId(s->getName()) == hardwareId(street))
      return true;
  }
  return false;
}

char SimulationEngine::freeTag() const {
  for (char c : {'A', 'B', 'C'}) {
    bool used = false;
    for (const auto &p : tags)
      if (p.second == c)
        used = true;
    if (!used)
      return c;
  }
  return '?';
}

// =============================================================================
// Moving vehicles + their LEDs
// =============================================================================
int SimulationEngine::hardwareId(const std::string &name) {
  // LED mapping: the street name gives its shift register (0..5)
  const char *streets[] = {"S1", "S2", "S3", "S4", "S5", "S6"};
  for (int k = 0; k < 6; ++k)
    if (name.find(streets[k]) != std::string::npos)
      return k;
  return -1;
}

void SimulationEngine::moveVehicles(double dt, Clock::time_point now,
                                    std::set<std::pair<int, int>> &leds) {
  for (auto it = activeVehicles.begin(); it != activeVehicles.end();) {
    auto &v = *it;
    Street *street = v->getCurrentStreet();
    if (!street) { // empty / invalid route: remove the vehicle
      tags.erase(v->getId());
      it = activeVehicles.erase(it);
      lastExitTime = now;
      continue;
    }

    // --- TRAFFIC LIGHT LOGIC ---
    bool stopped = false;
    {
      double progress = v->getProgressOnStreet() / street->getLength();
      std::string to = street->getTo();
      std::string from = street->getFrom();
      bool exitStreet = (to == "B1" || to == "B2");

      std::string redLight;
      if (lightI1Red) {
        bool approachingI1 = (progress >= 0.85 && to == "I1");
        bool justLeftI1 = (progress < 0.10 && from == "I1" && !exitStreet);
        if (approachingI1 || justLeftI1) redLight = "I1";
      }
      if (lightI4Red) {
        bool approachingI4 = (progress >= 0.85 && to == "I4");
        bool justLeftI4 = (progress < 0.10 && from == "I4" && !exitStreet);
        if (approachingI4 || justLeftI4) redLight = "I4";
      }
      stopped = !redLight.empty();

      // Print only once: when the vehicle stops and when it moves on
      bool wasStopped = waitingAtLight.count(v->getId()) > 0;
      if (stopped && !wasStopped) {
        detail("[Red light] " + v->getId() + " waits at " + redLight);
        waitingAtLight[v->getId()] = redLight;
      } else if (!stopped && wasStopped) {
        detail("[Green light] " + v->getId() + " moves on");
        waitingAtLight.erase(v->getId());
      }
    }

    bool finishedStreet = false;
    if (!stopped)
      finishedStreet = v->advance(dt, street->getSpeedLimit());

    if (finishedStreet) {
      detail("> [" + v->getId() + "] finished " + street->getName());

      // Observer: the intersection at the end of the street notifies its
      // observers. B1/B2 are the exits of the diorama.
      std::string to = street->getTo();
      if (auto *node = network.getIntersectionByName(to)) {
        if (to == "B1" || to == "B2")
          node->vehicleExits(*v);
        else
          node->vehicleEnters(*v);
      }
    }

    street = v->getCurrentStreet();

    if (!street) {
      detail("> [" + v->getId() + "] left the map.");
      ++vehiclesCompleted;
      tags.erase(v->getId());
      waitingAtLight.erase(v->getId());
      lastPrintedLed.erase(v->getId());

      // The vehicle goes back to the queue => the simulation runs forever
      v->setRoute({});
      waitingVehicles.push_back(std::move(v));
      it = activeVehicles.erase(it);
      lastExitTime = now;
      continue;
    }

    std::string name = street->getName();
    int id = hardwareId(name);
    bool reversed = name.find("_rev") != std::string::npos;
    if (id == 0 || id == 1)
      reversed = !reversed; // S1 and S2 are mounted the other way round on the diorama

    if (id != -1) {
      double progress = v->getProgressOnStreet() / street->getLength();
      int baseLed = std::min(7, (int)(progress * 8.0));

      // The vehicle's size (polymorphic): motorcycle 1 LED, car 2, truck 3
      for (int i = 0; i < v->getLedLength(); ++i) {
        int logical = baseLed - i;
        if (logical >= 0 && logical < 8)
          leds.insert({id, reversed ? 7 - logical : logical});
      }

      if (lastPrintedLed[v->getId()] != baseLed) {
        detail("[Sim] " + v->getId() + " on " + name +
               " - LED base: " + std::to_string(baseLed) +
               " (progress: " + std::to_string((int)(progress * 100)) + "%)");
        lastPrintedLed[v->getId()] = baseLed;
      }
    }

    ++it;
  }
}

// Closed roads blink: all 8 LEDs on for 0.5 s, off for 0.5 s
// (vehicles driving on them stay lit during the "off" phase).
void SimulationEngine::addClosedRoadLeds(std::set<std::pair<int, int>> &leds) const {
  bool onPhase = (ticks / 5) % 2 == 0;
  if (!onPhase)
    return;
  for (const auto &street : network.getClosedStreets()) {
    int id = hardwareId(street);
    if (id == -1)
      continue;
    for (int i = 0; i < 8; ++i)
      leds.insert({id, i});
  }
}

// Only the LEDs that changed state are sent to the Arduino
void SimulationEngine::sendLeds(const std::set<std::pair<int, int>> &leds) {
  for (const auto &old : ledsOn)
    if (leds.find(old) == leds.end())
      hardware->setLed(old.first, old.second, false);
  for (const auto &led : leds)
    if (ledsOn.find(led) == ledsOn.end())
      hardware->setLed(led.first, led.second, true);
  ledsOn = leds;
}

// =============================================================================
// Barriers (state-driven, non-blocking)
// =============================================================================
void SimulationEngine::updateBarriers() {
  bool openB1 = false;
  bool openB2 = false;

  for (const auto &v : activeVehicles) {
    Street *s = v->getCurrentStreet();
    if (!s)
      continue;
    std::string name = s->getName();
    double progress = v->getProgressOnStreet() / s->getLength();

    if (name == "S1" && progress > 0.90) openB1 = true;     // leaving through B1
    if (name == "S1_rev" && progress < 0.10) openB1 = true; // entering through B1
    if (name == "S6" && progress > 0.90) openB2 = true;     // leaving through B2
    if (name == "S6_rev" && progress < 0.10) openB2 = true; // entering through B2
  }

  if (openB1 != barrier1Open) {
    barrier1Open = openB1;
    hardware->setBarrier(1, barrier1Open);
  }
  if (openB2 != barrier2Open) {
    barrier2Open = openB2;
    hardware->setBarrier(2, barrier2Open);
  }
}

// =============================================================================
// Snapshot for the Dashboard
// =============================================================================
SimulationState SimulationEngine::buildState() const {
  SimulationState s;
  s.mode = mode;
  s.speed = speedMultiplier;
  s.paused = paused;
  s.arduinoConnected = hardware->isConnected();
  s.port = hardware->getPort();
  s.lightI1Green = !lightI1Red;
  s.lightI4Green = !lightI4Red;
  s.barrier1Open = barrier1Open;
  s.barrier2Open = barrier2Open;
  s.closedStreets = network.getClosedStreets();
  s.vehiclesWaiting = waitingVehicles.size();
  s.vehiclesCompleted = vehiclesCompleted;

  for (const auto &v : activeVehicles) {
    Street *street = v->getCurrentStreet();
    if (!street)
      continue;
    VehicleView view;
    auto tagIt = tags.find(v->getId());
    view.tag = (tagIt != tags.end()) ? tagIt->second : '?';
    view.id = v->getId();
    view.type = v->getType();
    view.street = street->getName();
    view.progress = (int)(100.0 * v->getProgressOnStreet() / street->getLength());
    view.next = street->getTo();
    view.exit = v->getFinalDestination();
    auto waitIt = waitingAtLight.find(v->getId());
    view.waitingAt = (waitIt != waitingAtLight.end()) ? waitIt->second : "";
    s.vehicles.push_back(view);
  }
  std::sort(s.vehicles.begin(), s.vehicles.end(),
            [](const VehicleView &a, const VehicleView &b) { return a.tag < b.tag; });
  return s;
}
