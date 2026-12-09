#pragma once
#include "Thermostat.h"
#include <ArduinoJson.h>
#include <ctime>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string>
namespace thermostat {
class MqttCommands {
 std::atomic<double> setpoint_{NAN};
 std::atomic<int> mode_{-1};
public:
 bool receive(const std::string& base,const std::string& topic,const std::string& payload){
  if(payload.empty()||payload.size()>512)return false;
  if(topic==base+"/commands"){
   JsonDocument d;if(deserializeJson(d,payload))return false;
   if(!d["command"].is<std::string>())return false;
   if(!d["expiresAt"].isNull()&&(!d["expiresAt"].is<int64_t>()||std::time(nullptr)<1700000000||d["expiresAt"].as<int64_t>()<=std::time(nullptr)))return false;
   const auto name=d["command"].as<std::string>();
   if(name=="mode"&&d["value"].is<std::string>())return receive(base,base+"/mode/set",d["value"].as<std::string>());
   if(name=="setpoint"&&d["value"].is<double>()){
    const auto value=d["value"].as<double>();Controller validator;if(!validator.setSetpoint(value))return false;setpoint_=value;return true;
   }
   return false;
  }
  if(payload.size()>32)return false;
  if(topic==base+"/mode/set"){
   for(auto m:{OperatingMode::Auto,OperatingMode::Eco,OperatingMode::Confort})if(payload==modeName(m)){mode_=static_cast<int>(m);return true;}
  }else if(topic==base+"/setpoint/set"){
   char* end=nullptr;double value=std::strtod(payload.c_str(),&end);Controller validator;
   if(end!=payload.c_str()&&end==payload.c_str()+payload.size()&&validator.setSetpoint(value)){setpoint_=value;return true;}
  }
  return false;
 }
 std::optional<double> takeSetpoint(){double v=setpoint_.exchange(NAN);return std::isfinite(v)?std::optional<double>(v):std::nullopt;}
 std::optional<OperatingMode> takeMode(){int v=mode_.exchange(-1);return v<0?std::nullopt:std::optional<OperatingMode>(static_cast<OperatingMode>(v));}
};
}
