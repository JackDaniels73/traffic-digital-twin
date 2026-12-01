#include "Logger.hpp"
#include <chrono>
#include <ctime>
#include <iostream>

Logger::Logger(const std::string& filename, bool writeToFile, bool writeToConsole)
    : writeToFile(writeToFile), writeToConsole(writeToConsole) {
    if (this->writeToFile) {
        logFile.open(filename, std::ios::app);
        if (!logFile.is_open()) {
            std::cerr << "Could not open the log file: " << filename << std::endl;
        }
    }
}

Logger::~Logger() {
    if (logFile.is_open()) {
        logFile.close();
    }
}

void Logger::update(const std::string& message) {
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);

    // Timestamp
    char timeBuffer[26];
#ifdef _WIN32
    ctime_s(timeBuffer, sizeof(timeBuffer), &now_c);
#else
    ctime_r(&now_c, timeBuffer);
#endif

    std::string timeStr(timeBuffer);
    timeStr.pop_back(); // remove the trailing newline

    std::string formattedMessage = "[" + timeStr + "] " + message;

    if (writeToConsole) std::cout << formattedMessage << std::endl;

    if (writeToFile && logFile.is_open()) {
        logFile << formattedMessage << std::endl;
    }
}
