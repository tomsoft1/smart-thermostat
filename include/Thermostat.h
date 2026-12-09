#pragma once
#include "config.h"
#include <cstdint>
#include <optional>
namespace thermostat {
struct Measurement { double temperature; double humidity; uint32_t at; };
struct State {
    double setpoint = kDefaultSetpoint;
    std::optional<Measurement> measurement;
    bool sensorOnline = false;
    bool enabled = true;
    bool manualHeating = false;
    bool heatingRequested = false;
    bool relayOn = false; // Confort at startup, independent of demand
};
struct Config {
    double hysteresis = kHysteresis;
    uint32_t minimumSwitchMs = kMinimumSwitchMs;
    uint32_t staleMs = kStaleMs;
    bool invertedRelay = true;
};
class Controller {
public:
    explicit Controller(Config config = {});
    bool setSetpoint(double value);
    void setEnabled(bool enabled) { state_.enabled=enabled; if(!enabled) manualOffline_.reset(); }
    void setManualHeating(bool on) { state_.enabled = on; manualOffline_ = on; }
    void rotate(int steps);
    bool sample(Measurement value, uint32_t now);
    void tick(uint32_t now);
    const State& state() const { return state_; }
private:
    Config config_;
    State state_;
    bool commanded_ = false;
    std::optional<bool> manualOffline_;
    uint32_t lastSwitch_ = 0;
};
// Adapters must return promptly; no delay or network I/O in UI/controller.
class Sensor { public: virtual ~Sensor() = default; virtual std::optional<Measurement> read(uint32_t now) = 0; };
class RotaryEncoder { public: virtual ~RotaryEncoder() = default; virtual int steps() = 0; virtual bool pressed() = 0; };
class Display { public: virtual ~Display() = default; virtual void render(const State&) = 0; };
class Relay { public: virtual ~Relay() = default; virtual void write(bool on) = 0; };
class Settings { public: virtual ~Settings() = default; virtual std::optional<double> load() = 0; virtual bool save(double setpoint) = 0; };
}
