#pragma once
#include <cstdint>
namespace thermostat {
constexpr double kDefaultSetpoint = 19.0;
constexpr double kMinSetpoint = 7.0;
constexpr double kMaxSetpoint = 28.0;
constexpr double kHysteresis = 0.3;
constexpr uint32_t kSampleMs = 5000;
constexpr uint32_t kMinimumSwitchMs = 60000;
constexpr uint32_t kStaleMs = 15000;
}
