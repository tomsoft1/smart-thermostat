#if defined(THERMOSTAT_ELECROW_21) || defined(THERMOSTAT_TDISPLAY_S3)
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#ifdef THERMOSTAT_MATTER
#include <mbedtls/platform.h>
#endif
#include <Adafruit_SHT31.h>
#include "hardware/FirmwareTarget.h"
#include "connection/EspConnection.h"
#include "connection/ConnectionWifiService.h"
#include <memory>
#include <algorithm>
using namespace thermostat;
namespace {
target::Board board;
Controller controller;
target::Screen screen;
Adafruit_SHT31 sensor(&Wire);
std::unique_ptr<ConnectionManager> connections;
std::unique_ptr<EspConnectionRuntime> services;
std::unique_ptr<ConnectionWifiService> wifiService;
std::unique_ptr<WifiSetup> wifiSetup;
uint32_t lastSample=0,changed=0,lastDiagnostic=0;
bool ready=false,sensorFound=false,dirty=false;
void scanI2c(){
 Serial.printf("[i2c] startup scan SDA=%d SCL=%d\n",target::sda,target::scl);
 unsigned found=0;
 for(uint8_t address=8;address<0x78;address++){
  Wire.beginTransmission(address);uint8_t result=Wire.endTransmission();
  if(result==0){Serial.printf("[i2c] address=0x%02X responds\n",address);found++;}
  else if(result!=2)Serial.printf("[i2c] address=0x%02X error=%u\n",address,result);
 }
 Serial.printf("[i2c] scan complete: %u devices\n",found);
}
void sampleSensor(uint32_t now){
 if(!sensorFound){
  for(uint8_t address:{0x44,0x45})if(sensor.begin(address)){sensorFound=true;Serial.printf("[sensor] SHT31 initialized at 0x%02X\n",address);break;}
 }
 float temperature=NAN,humidity=NAN;
 if(sensorFound && sensor.readBoth(&temperature,&humidity)){
  controller.sample({temperature,humidity,now},now);
  Serial.printf("[sensor] temperature=%.2fC humidity=%.1f%%\n",temperature,humidity);
 }
 else{
  if(sensorFound)Serial.println("[sensor] SHT31 measurement failed (I2C/read/CRC)");
  sensorFound=false;controller.sample({NAN,NAN,now},now);
 }
}
void saveSetpoint(){Preferences prefs;if(prefs.begin("thermostat",false)){prefs.putBool("heat-enabled",controller.state().enabled);prefs.putInt("mode",static_cast<int>(controller.state().mode));if(prefs.putDouble("setpoint",controller.state().setpoint)==0)Serial.println("[storage] setpoint save failed");prefs.end();}dirty=false;}
}
void setup(){
 Serial.begin(115200);delay(200);
#ifdef THERMOSTAT_MATTER
 Serial.printf("\n[thermostat] %s firmware 0.8.0-matter-dev starting\n",target::name);
#else
 Serial.printf("\n[thermostat] %s firmware 0.8.0 starting (without Matter)\n",target::name);
#endif
 if(!board.begin()){Serial.println("[thermostat] Hardware initialization failed; no relay control started");return;}
#ifdef THERMOSTAT_MATTER
 heap_caps_malloc_extmem_enable(0);
 // TLS (weather/MQTT) must not consume the internal radio reserve.
 mbedtls_platform_set_calloc_free([](size_t count,size_t size)->void*{return heap_caps_calloc(count,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);},heap_caps_free);
 heap_caps_register_failed_alloc_callback([](size_t bytes,uint32_t caps,const char* function){esp_rom_printf("[memory] allocation_failed bytes=%u caps=0x%x function=%s internal=%u largest=%u\n",unsigned(bytes),unsigned(caps),function,unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));});
#endif
 scanI2c();
 const auto initialConfig=EspConnectionRuntime::loadConfig();
 Preferences prefs;if(prefs.begin("thermostat",false)){controller.setSetpoint(prefs.isKey("setpoint")?prefs.getDouble("setpoint",kDefaultSetpoint):kDefaultSetpoint);controller.setEnabled(prefs.getBool("heat-enabled",true));if(controller.state().enabled){int mode=prefs.getInt("mode",0);if(mode>=0&&mode<=2)controller.setMode(static_cast<OperatingMode>(mode));}prefs.end();}
 connections.reset(new ConnectionManager(initialConfig,false,"http://192.168.4.1",EspConnectionRuntime::apName()));
 services.reset(new EspConnectionRuntime(*connections));
 bool networkReady=services->start();Serial.printf("[network] services=%s\n",networkReady?"ready":"failed (see stage diagnostics)");
 wifiService.reset(new ConnectionWifiService(*connections,false));wifiSetup.reset(new WifiSetup(*wifiService,connections.get()));
 screen.create(lv_screen_active(),target::width,*wifiSetup);
 sampleSensor(millis());lastSample=millis();screen.render(controller.state());connections->publishState(controller.state());lv_timer_handler();ready=true;
 // One startup measurement keeps device rendering performance observable.
 lv_obj_invalidate(lv_screen_active());uint32_t started=micros();lv_refr_now(nullptr);
 Serial.printf("[render] full frame=%lu us\n",static_cast<unsigned long>(micros()-started));

 Serial.printf("[thermostat] LVGL ready; SHT31=%s; setpoint=%.1f\n",sensorFound?"ready":"not connected",controller.state().setpoint);
}
void loop(){
 if(!ready){delay(100);return;}
 uint32_t now=millis();
 int steps=board.takeSteps();board.tick();
 if(steps && !screen.rotate(steps)){
#ifdef THERMOSTAT_TDISPLAY_S3
  if(!controller.state().sensorOnline)controller.setManualHeating(steps>0);
  else controller.rotate(steps);
#else
  controller.rotate(steps);
#endif
  dirty=true;changed=now;
 }
 if(board.takePress())screen.press();
 if(auto enabled=connections->takeHeatingEnabled()){
  if(!controller.state().sensorOnline)controller.setManualHeating(*enabled);
  else controller.setEnabled(*enabled);
  dirty=true;changed=now;
 }
 if(auto mode=connections->takeMode()){controller.setMode(*mode);dirty=true;changed=now;}
 if(auto value=connections->takeSetpoint()){controller.setSetpoint(*value);dirty=true;changed=now;}
 if(uint32_t(now-lastSample)>=kSampleMs){lastSample=now;sampleSensor(now);}
 controller.tick(now);wifiSetup->tick(now);connections->publishState(controller.state());
 // Avoid rebuilding labels continuously: LVGL remains serviced on every pass.
 static uint32_t lastRender=0;
 if(steps||uint32_t(now-lastRender)>=100){
#ifdef THERMOSTAT_TDISPLAY_S3
  const auto cfg=connections->config();const auto rep=connections->report();
  screen.renderShelly(!cfg.shellyHost.empty(),cfg.shellyEnabled,rep.shellyOnline);
  screen.render(controller.state());screen.renderWeather(rep.weather);
#else
  screen.render(controller.state());screen.renderWeather(connections->report().weather);
#endif
  lastRender=now;
 }
 uint32_t frameStarted=micros();lv_timer_handler();
 static uint32_t maxFrameUs=0;maxFrameUs=std::max(maxFrameUs,uint32_t(micros()-frameStarted));
 if(dirty&&uint32_t(now-changed)>=1000)saveSetpoint();
 if(uint32_t(now-lastDiagnostic)>=10000){lastDiagnostic=now;Serial.printf("[health] uptime=%lus sensor=%s target=%.1f heap=%u max_render=%luus\n",static_cast<unsigned long>(now/1000),controller.state().sensorOnline?"online":"offline",controller.state().setpoint,ESP.getFreeHeap(),static_cast<unsigned long>(maxFrameUs));maxFrameUs=0;}
 delay(3);
}
#endif
