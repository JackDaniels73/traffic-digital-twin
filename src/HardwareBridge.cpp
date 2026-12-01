#include "HardwareBridge.hpp"
#include <iostream>

#ifdef __linux__
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

SerialHardwareBridge::SerialHardwareBridge(const std::string &port)
    : portName(port), connected(false) {
  std::cout << "[HardwareBridge] Connecting to the Arduino on " << portName
            << "...\n";

#ifdef __linux__
  serial_fd = open(portName.c_str(), O_RDWR | O_NOCTTY | O_NDELAY);
  if (serial_fd != -1) {
    struct termios options;
    tcgetattr(serial_fd, &options);

    // RAW mode (no special characters, no echo)
    cfmakeraw(&options);

    cfsetispeed(&options, B9600);
    cfsetospeed(&options, B9600);

    // 8N1
    options.c_cflag &= ~PARENB;
    options.c_cflag &= ~CSTOPB;
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;

    // No hardware/software flow control
    options.c_cflag &= ~CRTSCTS;
    options.c_iflag &= ~(IXON | IXOFF | IXANY);

    options.c_cflag |= (CLOCAL | CREAD);

    tcsetattr(serial_fd, TCSANOW, &options);

    std::cout << "[HardwareBridge] Waiting 2 seconds for the Arduino to reset "
                 "(bootloader)...\n";
    sleep(2); // CRITICAL: opening the port resets the Arduino

    connected = true;
    std::cout << "[HardwareBridge] Connected (Linux serial I/O).\n";
  } else {
    std::cout << "[HardwareBridge] ERROR: could not open the serial port.\n"
              << "[HardwareBridge] Running OFFLINE: commands are only shown "
                 "in the terminal.\n";
  }
#else
  connected = true;
  std::cout << "[HardwareBridge] Connected (Windows mock, no real serial).\n";
#endif
}

SerialHardwareBridge::~SerialHardwareBridge() {
  if (connected) {
    std::cout << "[HardwareBridge] Closing the connection to " << portName
              << "...\n";
#ifdef __linux__
    if (serial_fd != -1)
      close(serial_fd);
#endif
  }
}

void SerialHardwareBridge::send(const std::string &cmd) {
  if (!connected) {
    if (echo)
      std::cout << "[Serial TX (offline)] -> " << cmd;
    return;
  }

  if (echo)
    std::cout << "[Serial TX] -> " << cmd;
#ifdef __linux__
  if (serial_fd != -1)
    write(serial_fd, cmd.c_str(), cmd.length());
#endif
}

void SerialHardwareBridge::setLed(int streetId, int position, bool on) {
  // Protocol: L<streetId>,<position>,<1/0>
  // The Arduino sets the matching bit in its 74HC595 chain
  send("L" + std::to_string(streetId) + "," + std::to_string(position) + "," +
       (on ? "1" : "0") + "\n");
}

void SerialHardwareBridge::setBarrier(int barrierId, bool open) {
  // Protocol: B<id>,<1/0>
  send("B" + std::to_string(barrierId) + "," + (open ? "1" : "0") + "\n");
}

void SerialHardwareBridge::setTrafficLight(int lightId, const std::string &color) {
  // Protocol: T<id>,<R/G>
  send("T" + std::to_string(lightId) + "," + color + "\n");
}
