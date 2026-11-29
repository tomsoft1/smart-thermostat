#ifdef THERMOSTAT_SERVICES_CHECK
#include <Arduino.h>
#include "connection/EspConnection.h"
using namespace thermostat;
// Compile-only harness, not an Elecrow display firmware. No GPIO or sensor assumptions.
static ConnectionManager* connections=nullptr;
static EspConnectionRuntime* runtime=nullptr;
void setup(){
 Serial.begin(115200);
 connections=new ConnectionManager(EspConnectionRuntime::loadConfig(),false,"http://192.168.4.1",EspConnectionRuntime::apName());
 runtime=new EspConnectionRuntime(*connections);
 if(!runtime->start())Serial.println("Services indisponibles : LittleFS doit etre televerse");
}
void loop(){delay(10);}
#endif
