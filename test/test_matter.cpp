#include "matter/MatterService.h"
#include <cassert>
#include <limits>
#include <iostream>
using namespace thermostat;
int main(int argc,char** argv){
 if(argc==3&&std::string(argv[1])=="--qr"){std::cout<<matterQrSvg(argv[2]);return 0;}
 MatterBridge bridge;
 assert(!bridge.takeSetpoint());assert(!bridge.takeEnabled());
 for(double invalid:{6.5,28.5,19.1,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()})assert(!bridge.setpoint(invalid));
 assert(bridge.setpoint(7));assert(bridge.takeSetpoint()==7);assert(!bridge.takeSetpoint());
 assert(bridge.setpoint(28));assert(bridge.setpoint(21.5));assert(bridge.takeSetpoint()==21.5);
 assert(!bridge.mode(3));assert(!bridge.mode(1));assert(bridge.mode(0));auto off=bridge.takeEnabled();assert(off.has_value()&&!off.value());
 assert(bridge.mode(4));assert(bridge.takeEnabled()==true);
 Controller c;c.sample({10,50,0},0);assert(c.state().heatingRequested);c.setEnabled(false);c.tick(1);assert(!c.state().heatingRequested&&c.state().relayOn);
 c.sample({std::numeric_limits<double>::quiet_NaN(),50,2},2);assert(!c.state().heatingRequested&&c.state().relayOn);
 c.setEnabled(true);c.tick(3);assert(!c.state().relayOn); // normal missing-sensor fallback restored
 assert(matterQrSvg("https://example.com").empty());assert(matterQrSvg("MT:"+std::string(129,'x')).empty());
 auto svg=matterQrSvg("MT:Y.K9042C00KA0648G00");assert(svg.find("<svg")!=std::string::npos);assert(svg.find("<path")!=std::string::npos);assert(svg.find("https://")==std::string::npos);assert(svg.size()<24000);
 std::cout<<"Matter command validation, mode safety, mailbox and local QR passed\n";
}
