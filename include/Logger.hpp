#ifndef LOGGER_HPP
#define LOGGER_HPP

#include <fstream>
#include <string>
#include "Observer.hpp"

// Observer that writes every event, with a timestamp, to a log file and
// (optionally) to the console.
class Logger : public IObserver {
private:
    std::ofstream logFile;
    bool writeToFile;
    bool writeToConsole; // false when the dashboard owns the terminal

public:
    Logger(const std::string& filename = "traffic_log.txt", bool writeToFile = true,
           bool writeToConsole = true);
    ~Logger() override;

    // Called by a Subject when it notifies its observers
    void update(const std::string& message) override;
};

#endif // LOGGER_HPP
