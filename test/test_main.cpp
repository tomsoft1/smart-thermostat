#include "Thermostat.h"
#include "DisplayIdle.h"
#include "RotaryDecoder.h"
#include "FileSettings.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <cstdio>
using namespace thermostat;
#define CHECK(x) do { if (!(x)) { std::cerr << "Failure line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)
int main() {
    DisplayIdle idle;
    CHECK(idle.brightness(119999)==204);
    CHECK(idle.brightness(120000)==40);
    CHECK(idle.brightness(299999)==40);
    CHECK(idle.brightness(300000)==0);
    idle.activity(300001); CHECK(idle.brightness(300001)==204);
    idle.activity(0xfffffff0u); CHECK(idle.brightness(uint32_t(0xfffffff0u+120000u))==40);
    {DisplayIdle touch;
     CHECK(touch.acceptTouch(true,1));CHECK(!touch.acceptTouch(false,2));
     CHECK(!touch.acceptTouch(true,120002));CHECK(touch.brightness(120002)==204);
     CHECK(!touch.acceptTouch(true,120003));CHECK(!touch.acceptTouch(false,120004));
     CHECK(touch.acceptTouch(true,120005));CHECK(!touch.acceptTouch(false,120006));
     CHECK(!touch.acceptTouch(true,420006));CHECK(touch.brightness(420006)==204);
     CHECK(!touch.acceptTouch(true,420007));CHECK(!touch.acceptTouch(false,420008));
     CHECK(touch.acceptTouch(true,420009));
    }
    Controller c;
    CHECK(c.state().setpoint == 19);
    CHECK(!c.state().relayOn && !c.state().sensorOnline);
    CHECK(!c.setSetpoint(6.5)); CHECK(!c.setSetpoint(28.5));
    CHECK(!c.setSetpoint(19.1)); CHECK(!c.setSetpoint(NAN));
    RotaryDecoder encoder(3);
    int movement=0;
    // Each half-cycle is a physical detent (11 -> 00, then 00 -> 11).
    // Bounce before and after the detent must not add another step.
    for(auto phase:{2,3,2,0,2,0})movement+=encoder.update(phase);
    CHECK(movement==1);c.rotate(movement);CHECK(c.state().setpoint==19.5);
    movement=0;for(auto phase:{1,3,1,3})movement+=encoder.update(phase);
    CHECK(movement==1);c.rotate(movement);CHECK(c.state().setpoint==20);
    movement=0;for(auto phase:{1,0})movement+=encoder.update(phase);
    CHECK(movement==-1);c.rotate(movement);CHECK(c.state().setpoint==19.5);
    movement=0;for(auto phase:{2,3})movement+=encoder.update(phase);
    CHECK(movement==-1);c.rotate(movement);CHECK(c.state().setpoint==19);
    RotaryDecoder fromLow(0);CHECK(fromLow.update(1)==0);CHECK(fromLow.update(3)==1);
    RotaryDecoder invalid(3);CHECK(invalid.update(0)==0);CHECK(invalid.update(3)==0);
    c.rotate(100); CHECK(c.state().setpoint == 28);
    c.rotate(-100); CHECK(c.state().setpoint == 7); c.setSetpoint(19);
    c.sample({18.6,52,0},0); CHECK(c.state().heatingRequested && !c.state().relayOn);
    c.sample({19.4,52,59999},59999); CHECK(c.state().heatingRequested);
    c.sample({19.4,52,60000},60000); CHECK(!c.state().heatingRequested && c.state().relayOn);
    c.sample({19,52,120000},120000); CHECK(!c.state().heatingRequested);
    c.sample({18.7,52,125000},125000); CHECK(!c.state().heatingRequested);
    c.sample({18.6,52,130000},130000); CHECK(c.state().heatingRequested);
    c.sample({19.3,52,190000},190000); CHECK(c.state().heatingRequested);
    c.sample({19.4,52,195000},195000); CHECK(c.state().relayOn);
    c.tick(210001); CHECK(!c.state().sensorOnline && !c.state().relayOn && !c.state().heatingRequested);
    CHECK(!c.sample({NAN,50,220000},220000));
    CHECK(!c.sample({18,101,220000},220000));
    CHECK(!c.sample({18,50,0},220000));
    Config cfg; cfg.invertedRelay=false; Controller direct(cfg);
    direct.sample({18,50,0},0); CHECK(direct.state().relayOn);
    Controller wrap; const uint32_t start = 0xfffffff0u;
    wrap.sample({18,50,start},start);
    wrap.sample({20,50,uint32_t(start+60000)},uint32_t(start+60000)); CHECK(wrap.state().relayOn);
    Controller fresh; fresh.sample({20,50,0},0); CHECK(fresh.state().relayOn);
    fresh.tick(kStaleMs); CHECK(fresh.state().sensorOnline);
    fresh.tick(kStaleMs+1); CHECK(!fresh.state().sensorOnline && !fresh.state().relayOn);
    // Manual ON/OFF without sensor, then automatic recovery once sensor returns.
    Controller manual; manual.tick(0); CHECK(!manual.state().sensorOnline && !manual.state().heatingRequested && !manual.state().manualHeating && !manual.state().relayOn);
    manual.setManualHeating(true); manual.tick(10); CHECK(manual.state().enabled && manual.state().manualHeating && manual.state().heatingRequested && !manual.state().relayOn);
    manual.setManualHeating(false); manual.tick(20); CHECK(!manual.state().enabled && !manual.state().manualHeating && !manual.state().heatingRequested && manual.state().relayOn);
    manual.setManualHeating(true); manual.tick(30); manual.sample({21.0,50,40},40); CHECK(manual.state().sensorOnline && !manual.state().manualHeating);
    manual.sample({21.0,50,60050},60050); CHECK(!manual.state().heatingRequested && manual.state().relayOn);
    const char* path = ".settings-test"; FileSettings settings(path);
    std::remove(path); CHECK(!settings.load()); CHECK(settings.save(20.5));
    CHECK(settings.load() == 20.5); CHECK(!settings.save(29)); CHECK(settings.load() == 20.5);
    std::remove(path);
    std::cout << "All regulation and persistence checks passed\n";
}
