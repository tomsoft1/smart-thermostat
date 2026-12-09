#include "connection/MqttCommands.h"
#include <cassert>
#include <iostream>
using namespace thermostat;
int main(){
 MqttCommands c;const std::string base="osc/test/device";
 assert(c.receive(base,base+"/setpoint/set","20.5"));assert(c.takeSetpoint()==20.5);assert(!c.takeSetpoint());
 for(const auto& v:{"nan","inf","20.1","29","20junk",""})assert(!c.receive(base,base+"/setpoint/set",v));
 assert(!c.receive(base,"other/mode/set","eco"));assert(!c.receive(base,base+"/mode/set","unknown"));
 assert(c.receive(base,base+"/commands",R"({"command":"mode","value":"eco"})"));assert(c.takeMode()==OperatingMode::Eco);
 assert(c.receive(base,base+"/commands",R"({"command":"setpoint","value":22.5})"));assert(c.takeSetpoint()==22.5);
 assert(!c.receive(base,base+"/commands",R"({"command":"setpoint","value":"22.5"})"));
 assert(!c.receive(base,base+"/commands",R"({"command":"mode","value":"confort","expiresAt":1})"));assert(!c.takeMode());
 Controller t(Config{.5,0,10000,true});t.setSetpoint(22.5);
 t.setMode(OperatingMode::Eco);t.tick(0);assert(t.state().relayOn&&!t.state().heatingRequested);
 t.setMode(OperatingMode::Confort);t.tick(1);assert(!t.state().relayOn&&t.state().heatingRequested);
 t.sample({25,50,2},2);assert(t.state().heatingRequested); // forced mode survives the sensor
 t.setMode(OperatingMode::Auto);t.tick(3);assert(!t.state().heatingRequested);assert(t.state().setpoint==22.5);
 t.sample({19,50,4},4);assert(t.state().heatingRequested);
 t.setMode(OperatingMode::Eco);t.setEnabled(true);t.tick(5);assert(t.state().mode==OperatingMode::Auto);
 std::cout<<"MQTT commands: validation, expiry, forced modes and auto setpoint passed\n";
}
