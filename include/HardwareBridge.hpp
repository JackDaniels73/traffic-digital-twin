#ifndef HARDWARE_BRIDGE_HPP
#define HARDWARE_BRIDGE_HPP

#include <string>

// Interface for talking to the physical diorama.
// The engine only knows this interface, so it runs the same with or without
// the Arduino plugged in.
class IHardwareBridge {
public:
    virtual ~IHardwareBridge() = default;

    // Turn one LED on/off: streetId = shift register (0..5), position = LED (0..7)
    virtual void setLed(int streetId, int position, bool on) = 0;

    // Open/close a barrier servo
    virtual void setBarrier(int barrierId, bool open) = 0;

    // Set a traffic light ("G" = green, "R" = red)
    virtual void setTrafficLight(int lightId, const std::string& color) = 0;

    virtual bool isConnected() const = 0;
    virtual std::string getPort() const = 0;

    // Print (or not) every command sent to the terminal.
    // The dashboard turns this off so it doesn't flood the screen.
    virtual void setEcho(bool echo) = 0;
};

// Concrete implementation over a USB serial port
class SerialHardwareBridge : public IHardwareBridge {
private:
    std::string portName;
    bool connected;
    bool echo = true;

    // Sends one command over serial. Without an Arduino the command is only
    // printed (offline mode), so the simulation can still be followed.
    void send(const std::string& cmd);
#ifdef __linux__
    int serial_fd = -1;
#endif

public:
    explicit SerialHardwareBridge(const std::string& port = "COM3");
    ~SerialHardwareBridge() override;

    void setLed(int streetId, int position, bool on) override;
    void setBarrier(int barrierId, bool open) override;
    void setTrafficLight(int lightId, const std::string& color) override;

    bool isConnected() const override { return connected; }
    std::string getPort() const override { return portName; }
    void setEcho(bool e) override { echo = e; }
};

#endif // HARDWARE_BRIDGE_HPP
