#include "Thermostat.h"
#include "FileSettings.h"
#include <iostream>
#include <sstream>
using namespace thermostat;
int main() {
 Controller c; FileSettings settings(".settings");
 if(auto v=settings.load()) c.setSetpoint(*v);
 uint32_t now=0; double t=18.6,h=52; bool online=true;
 std::string line;
 while(std::getline(std::cin,line)) {
  std::istringstream in(line); std::string cmd; in>>cmd;
  if(cmd=="rotate") { int steps=0; in>>steps; c.rotate(steps); settings.save(c.state().setpoint); }
  if(cmd=="temperature") in>>t;
  if(cmd=="sensor") in>>online;
  if(cmd=="advance") { unsigned seconds=0; in>>seconds; for(unsigned i=0;i<seconds;i++){now+=1000;if(online && now%5000==0)c.sample({t,h,now},now);else c.tick(now);} }
  else if(online)c.sample({t,h,now},now); else c.sample({0,-1,now},now);
  const auto& s=c.state();
  std::cout<<"{\"setpoint\":"<<s.setpoint<<",\"temperature\":"<<t<<",\"humidity\":"<<h<<",\"heating\":"<<(s.heatingRequested?"true":"false")<<",\"relay\":"<<(s.relayOn?"true":"false")<<",\"sensor\":"<<(s.sensorOnline?"true":"false")<<",\"seconds\":"<<now/1000<<"}"<<std::endl;
 }
}
