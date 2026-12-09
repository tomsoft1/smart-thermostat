#pragma once
#include "Thermostat.h"
#include <atomic>
#include <cmath>
#include <optional>
#include <string>
namespace thermostat {
// No UI or network access from Matter callbacks. The controller loop consumes commands.
class MatterBridge {
 std::atomic<int> target_{-1},mode_{-1};
public:
 bool setpoint(double value){
  if(!std::isfinite(value)||value<kMinSetpoint||value>kMaxSetpoint||std::abs(value*2-std::round(value*2))>1e-6)return false;
  target_=int(std::lround(value*100));return true;
 }
 bool mode(unsigned value){if(value!=0&&value!=4)return false;mode_=value==4?1:0;return true;}
 std::optional<double> takeSetpoint(){int v=target_.exchange(-1);if(v<0)return {};return v/100.;}
 std::optional<bool> takeEnabled(){int v=mode_.exchange(-1);if(v<0)return {};return v==1;}
};
struct MatterWifi {std::string ssid,password;bool open=false;};
struct MatterReport {
 bool supported=false,started=false,commissioned=false,windowOpen=false;
 std::string detail="Matter non inclus dans ce firmware",manualCode,qrPayload;
 uint32_t freeInternal=0,largestInternal=0;
};
}
