#pragma once
#include "matter/MatterBridge.h"
#include <memory>
namespace thermostat {
class MatterService {
public:
 MatterService();~MatterService();
 void tick(const State& state,bool connected);
 bool openPairing();void closePairing();
 MatterReport report() const;
 std::optional<MatterWifi> takeWifi();
 std::optional<double> takeSetpoint();std::optional<bool> takeEnabled();
private:struct Impl;std::unique_ptr<Impl> impl_;
};
std::string matterQrSvg(const std::string& payload);
}
