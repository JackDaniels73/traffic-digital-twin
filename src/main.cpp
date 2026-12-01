#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <memory>
#include <string>
#include "Car.hpp"
#include "Dashboard.hpp"
#include "DioramaMap.hpp"
#include "Logger.hpp"
#include "Motorcycle.hpp"
#include "SimulationEngine.hpp"
#include "Truck.hpp"

#ifdef __linux__
#include <termios.h>
#include <unistd.h>
#endif

// -----------------------------------------------------------------------------
// Terminal in "one key = one command" mode (no Enter, no echo), so typing
// doesn't break the dashboard. The original settings are restored on exit,
// including on Ctrl+C.
// -----------------------------------------------------------------------------
#ifdef __linux__
namespace {
termios originalTerminal;
bool terminalChanged = false;

void restoreTerminal() {
    if (terminalChanged) {
        tcsetattr(STDIN_FILENO, TCSANOW, &originalTerminal);
        terminalChanged = false;
    }
    std::fputs("\033[?25h", stdout); // cursor visible
    std::fflush(stdout);
}

void onCtrlC(int) {
    restoreTerminal();
    std::fputs("\nStopped (Ctrl+C).\n", stdout);
    std::_Exit(0);
}

void singleKeyMode() {
    if (!isatty(STDIN_FILENO)) return; // redirected input (e.g. tests): leave it alone
    tcgetattr(STDIN_FILENO, &originalTerminal);
    termios t = originalTerminal;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
    terminalChanged = true;
    std::signal(SIGINT, onCtrlC);
}
} // namespace
#endif

int main(int argc, char* argv[]) {
    // --classic = the old text mode (everything scrolls in the terminal)
    bool classic = false;
    for (int k = 1; k < argc; ++k) {
        if (std::string(argv[k]) == "--classic") classic = true;
    }

    std::srand(static_cast<unsigned>(std::time(nullptr)));
    std::cout << "--- Traffic Digital Twin - Hardware-In-The-Loop simulation ---\n" << std::endl;

    // Order matters: the observers (logger, dashboard) are declared before the
    // engine, so they are destroyed AFTER it and no dangling pointers remain.
    Logger logger("traffic_log.txt", true, /*writeToConsole=*/classic);
    Dashboard dashboard;
    SimulationEngine engine;

    // 1. The city graph
    buildDioramaMap(engine.getNetwork());

    // 2. Observers. The log file gets every event. The dashboard only gets
    //    the important ones: the engine's events and the barriers (vehicles
    //    leaving the map), not every intersection a vehicle drives through.
    auto& network = engine.getNetwork();
    for (size_t k = 0; k < network.getIntersectionCount(); ++k) {
        Intersection* node = network.getIntersection(k);
        node->attach(&logger);
        bool isBarrier = node->getName() == "B1" || node->getName() == "B2";
        if (!classic && isBarrier) node->attach(&dashboard);
    }
    engine.attach(&logger);
    if (!classic) {
        engine.attach(&dashboard);
        engine.setDashboard(&dashboard);
    }

    // 3. Vehicles (they go back to the queue after crossing the diorama)
    for (int i = 1; i <= 5; ++i) {
        engine.addVehicle(std::make_unique<Car>("CAR-" + std::to_string(i), 60.0));
        engine.addVehicle(std::make_unique<Truck>("TRUCK-" + std::to_string(i), 50.0));
        engine.addVehicle(std::make_unique<Motorcycle>("MOTO-" + std::to_string(i), 80.0));
    }

    if (classic) {
        std::cout << "\n=== DIGITAL TWIN CONTROLS ===\n";
        std::cout << " [m]   Normal / Rush Hour mode\n";
        std::cout << " [1-6] Close / reopen a street (Normal mode only)\n";
        std::cout << " [+/-] Faster / slower simulation\n";
        std::cout << " [p]   Pause / resume\n";
        std::cout << " [q]   Quit\n";
        std::cout << "=============================\n\n";
    }

#ifdef __linux__
    singleKeyMode();
#endif

    // 4. Start the simulation
    engine.start();

    int c;
    while ((c = std::getchar()) != EOF && c != 'q' && c != 'Q') {
        if (c == '\n' || c == '\r' || c == ' ') continue;
        engine.sendCommand(static_cast<char>(c));
    }

    engine.stop();

#ifdef __linux__
    restoreTerminal();
#endif
    std::cout << "\nApplication stopped.\n";
    return 0;
}
