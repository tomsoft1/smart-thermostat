#include "Thermostat.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace thermostat {
Controller::Controller(Config config) : config_(config) {
    if (!std::isfinite(config.hysteresis) || config.hysteresis <= 0 ||
        config.minimumSwitchMs > 0x7fffffffu || config.staleMs > 0x7fffffffu)
        throw std::invalid_argument("Invalid regulation configuration");
    state_.relayOn = !config_.invertedRelay; // fault/startup fallback: Confort
}
bool Controller::setSetpoint(double value) {
    if (!std::isfinite(value) || value < kMinSetpoint || value > kMaxSetpoint ||
        std::abs(value * 2 - std::round(value * 2)) > 1e-6) return false;
    state_.setpoint = value;
    return true;
}
void Controller::rotate(int steps) {
    setSetpoint(std::clamp(state_.setpoint + static_cast<double>(steps) * 0.5,
                           kMinSetpoint, kMaxSetpoint));
}
bool Controller::sample(Measurement value, uint32_t now) {
    if (!std::isfinite(value.temperature) || value.temperature < -40 || value.temperature > 125 ||
        !std::isfinite(value.humidity) || value.humidity < 0 || value.humidity > 100 ||
        uint32_t(now - value.at) > config_.staleMs) {
        state_.measurement.reset();
        tick(now);
        return false;
    }
    state_.measurement = value;
    tick(now);
    return true;
}
void Controller::tick(uint32_t now) {
    state_.sensorOnline = state_.measurement &&
        uint32_t(now - state_.measurement->at) <= config_.staleMs;
    if (state_.sensorOnline) manualOffline_.reset();
    if(state_.mode!=OperatingMode::Auto){
        state_.manualHeating=true;state_.heatingRequested=state_.mode==OperatingMode::Confort;
        state_.relayOn=config_.invertedRelay?!state_.heatingRequested:state_.heatingRequested;
        lastSwitch_=now;commanded_=true;return;
    }
    if (!state_.enabled) {
        state_.manualHeating = false;
        state_.heatingRequested = false;
        state_.relayOn = config_.invertedRelay;
        lastSwitch_ = now;
        commanded_ = true;
        return;
    }
    if (!state_.sensorOnline) {
        if (manualOffline_.has_value() && *manualOffline_) {
            state_.manualHeating = true;
            state_.heatingRequested = true;
            const bool relay = !config_.invertedRelay;
            if (!commanded_ || state_.relayOn != relay) { state_.relayOn = relay; lastSwitch_ = now; commanded_ = true; }
            return;
        }
        state_.manualHeating = false;
        state_.heatingRequested = false;
        // Fault policy: let radiator's own thermostat regulate (Confort).
        // Safety fallback bypasses minimum switching interval.
        const bool fallback = !config_.invertedRelay;
        if (state_.relayOn != fallback) { state_.relayOn = fallback; lastSwitch_ = now; commanded_ = true; }
        return;
    }
    state_.manualHeating = false;
    bool desired = state_.heatingRequested;
    const double t = state_.measurement->temperature;
    if (t < state_.setpoint - config_.hysteresis) desired = true;
    if (t > state_.setpoint + config_.hysteresis) desired = false;
    const bool relay = config_.invertedRelay ? !desired : desired;
    if (commanded_ && relay != state_.relayOn && uint32_t(now-lastSwitch_) < config_.minimumSwitchMs) return;
    if (!commanded_ || relay != state_.relayOn) lastSwitch_ = now;
    commanded_ = true;
    state_.heatingRequested = desired;
    state_.relayOn = relay;
}
}
