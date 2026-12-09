#include "connection/ShellyLink.h"
#include "connection/ConnectionWifiService.h"
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <iostream>
#include <map>
#include <thread>
#include <chrono>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)
class Store:public ConfigStore {public:bool save(const ConnectionConfig&)override{saved++;return true;}int saved=0;};
class Backend:public ConnectionBackend {
public:
 bool simulated()const override{return true;}std::string address()const override{return "http://localhost";}
 void provisioning(bool active,const std::string& password)override{provisioned=active;apPassword=password;}
 JobResult run(const ConnectionJob& job)override{jobs++;if(job.kind=="shelly_watchdog"){ready=true;return {true,"Watchdog installe",{},7};}return {true,"Test reussi",{{"SSID",-42,true}},-1};}
 ConnectionReport tick(const ConnectionConfig& c,const State&)override{ConnectionReport r;r.watchdogReady=ready;r.shellyOnline=online;r.shelly="connected";last=c;return r;}
 std::optional<double> takeMqttSetpoint()override{auto result=incoming;incoming.reset();return result;}
 std::string apPassword;bool provisioned=false,ready=false,online=true;int jobs=0;ConnectionConfig last;std::optional<double> incoming;
};
class ScanBackend:public Backend {
public:
 JobResult result{true,"Scan termine",{{"SSID",-42,true}},-1};
 JobResult run(const ConnectionJob&)override{return result;}
 ConnectionReport tick(const ConnectionConfig&,const State&)override{ConnectionReport r;r.wifi="connected";return r;}
};
class Rpc:public RpcTransport {
public:
 std::vector<std::string> calls;bool output=false,running=true,fail=false;std::string code;int gen=3;
 bool call(const ConnectionConfig&,const std::string& method,JsonDocument& params,JsonDocument& result,std::string& error)override{
  calls.push_back(method);result.clear();if(fail){error="Offline";return false;}
  if(method=="Shelly.GetDeviceInfo"){result["gen"]=gen;result["id"]="shelly-test";}
  if(method=="Switch.GetStatus")result["output"]=output;
  if(method=="Switch.Set")output=params["on"].as<bool>();
  if(method=="Script.List")result["scripts"].to<JsonArray>();
  if(method=="Script.Create")result["id"]=3;
  if(method=="Script.GetCode"){result["data"]=code;result["left"]=0;}
  if(method=="Script.GetStatus")result["running"]=running;
  if(method=="Script.Stop")running=false;
  if(method=="Script.Start")running=true;
  if(method=="Script.PutCode")code=params["code"].as<std::string>();
  return true;
 }
};
static JsonDocument json(const ApiResponse& response){JsonDocument doc;CHECK(!deserializeJson(doc,response.body));return doc;}
int main(){
 {class Provisioner:public Backend{public:std::optional<MatterWifi> wifi;std::optional<bool> enabled;std::optional<MatterWifi> takeProvisionedWifi()override{auto v=wifi;wifi.reset();return v;}std::optional<bool> takeHeatingEnabled()override{auto v=enabled;enabled.reset();return v;}}backend;
  ConnectionConfig c;c.wifiSsid="Old";c.wifiPassword="old-password";c.mqttHost="broker.example";ConnectionManager m(c,true,"http://localhost","network-test");Store disk;
  backend.wifi=MatterWifi{"New","new-password",false};backend.enabled=false;m.process(backend,disk);
  CHECK(m.config().wifiSsid=="New");CHECK(m.config().wifiPassword=="new-password");CHECK(m.config().mqttHost=="broker.example");auto mode=m.takeHeatingEnabled();CHECK(mode.has_value()&&!mode.value());
  m.process(backend,disk);CHECK(disk.saved==1);CHECK(!m.takeHeatingEnabled());
  backend.wifi=MatterWifi{"Invalid","short",false};m.process(backend,disk);CHECK(m.config().wifiSsid=="New");CHECK(m.config().wifiPassword=="new-password");
 }

 {class MatterBackend:public Backend {public:bool window=false;JobResult run(const ConnectionJob& j)override{window=j.kind=="matter_open";return {true,"Matter",{},-1};}ConnectionReport tick(const ConnectionConfig&,const State&)override{ConnectionReport r;r.matter.supported=r.matter.started=true;r.matter.windowOpen=window;if(window){r.matter.manualCode="12345678901";r.matter.qrPayload="MT:TEST";}return r;}}backend;
  ConnectionManager m({},true,"http://localhost","matter-test");Store store;m.open();m.process(backend,store);
  CHECK(m.api("POST","/api/matter/open","{}","").status==401);JsonDocument login;login["code"]=m.accessCode();std::string body;serializeJson(login,body);auto token=json(m.api("POST","/api/login",body,""))["token"].as<std::string>();
  CHECK(m.api("GET","/api/matter/pairing","",token).status==409);
  CHECK(m.api("POST","/api/matter/open","{}",token).status==202);m.process(backend,store);
  CHECK(json(m.api("GET","/api/matter/pairing","",token))["manual_code"]=="12345678901");
  auto status=m.api("GET","/api/status","",token).body;CHECK(status.find("12345678901")==std::string::npos);CHECK(status.find("MT:TEST")==std::string::npos);
  CHECK(m.api("POST","/api/matter/close","{}",token).status==202);m.process(backend,store);CHECK(m.api("GET","/api/matter/pairing","",token).status==409);
  m.close();CHECK(m.api("GET","/api/matter/pairing","",token).status==423);
 }

 {class Disk:public ConfigStore{public:int calls=0;bool failing=true;ConnectionConfig written;bool save(const ConnectionConfig& c)override{calls++;written=c;return !failing;}}disk;
  ConnectionManager m({},true,"http://localhost","save-retry");Backend backend;m.open();
  JsonDocument login;login["code"]=m.accessCode();std::string body;serializeJson(login,body);auto token=json(m.api("POST","/api/login",body,""))["token"].as<std::string>();
  CHECK(m.api("PUT","/api/config",R"({"wifi":{"ssid":"Maison","password":"test-password"}})",token).status==202);
  m.process(backend,disk);CHECK(disk.calls==1);CHECK(json(m.api("GET","/api/status","",token))["configuration_saved"]==false);
  m.process(backend,disk);CHECK(disk.calls==1);
  CHECK(m.api("PUT","/api/config",R"({"wifi":{"hostname":"thermostat-salon"}})",token).status==202);
  disk.failing=false;std::this_thread::sleep_for(std::chrono::milliseconds(3100));m.process(backend,disk);
  CHECK(disk.calls==2);CHECK(disk.written.hostname=="thermostat-salon");CHECK(disk.written.wifiSsid=="Maison");CHECK(disk.written.wifiPassword=="test-password");
  CHECK(json(m.api("GET","/api/status","",token))["configuration_saved"]==true);
  ConnectionConfig reloaded;std::string error;CHECK(mergeConfig({},configJson(disk.written,true),reloaded,error));CHECK(reloaded.wifiSsid=="Maison");CHECK(reloaded.wifiPassword=="test-password");
 }

 ConnectionConfig osc;CHECK(!mqttTelemetryOnly(osc));osc.mqttHost="mqtt.opensensorcloud.com";CHECK(mqttTelemetryOnly(osc));
 {Controller sensor;ConnectionReport report;
 JsonDocument telemetry;CHECK(!deserializeJson(telemetry,mqttTelemetryJson(sensor.state(),report)));
 CHECK(telemetry["temperature"].isNull());CHECK(telemetry ["setpoint"]==19);CHECK(telemetry["relay_on"].isNull());CHECK(telemetry["weather"].isNull());
 sensor.sample({21.5,48,0},0);report.shellyOnline=true;report.shelly="connected";report.actualRelay=false;
 report.weather.state="ready";report.weather.city="Paris";report.weather.available=true;report.weather.code=3;report.weather.temperature=4.5;
 CHECK(!deserializeJson(telemetry,mqttTelemetryJson(sensor.state(),report)));CHECK(telemetry["temperature"]==21.5);CHECK(telemetry["humidity"]==48);
 CHECK(telemetry["shelly_online"].isNull());CHECK(telemetry["shelly_state"].isNull());CHECK(telemetry["sensor_online"].isNull());CHECK(telemetry["relay_on"].is<bool>());CHECK(telemetry["relay_on"]==false);CHECK(telemetry["heating_requested"]==sensor.state().heatingRequested);
 CHECK(telemetry["weather"].isNull());CHECK(telemetry["weather_condition"]=="Nuageux");CHECK(telemetry["weather_temperature"]==4.5);
 report.weather.stale=true;report.weather.state="cached";CHECK(!deserializeJson(telemetry,mqttTelemetryJson(sensor.state(),report)));CHECK(telemetry["weather_condition"].isNull());CHECK(telemetry["weather_temperature"].isNull());
 CHECK(mqttEventsJson(true,true,"connected",sensor.state(),report).empty());
 {State absent=sensor.state();absent.sensorOnline=false;JsonDocument e;CHECK(!deserializeJson(e,mqttEventsJson(true,true,"connected",absent,report)));CHECK(e["events"][0]["type"]=="sensor_unavailable");CHECK(!deserializeJson(e,mqttEventsJson(false,true,"connected",sensor.state(),report)));CHECK(e["events"][0]["type"]=="sensor_restored");
  JsonDocument flat;CHECK(!deserializeJson(flat,mqttEventsJson(true,true,"connected",absent,report,true)));CHECK(flat["sensor_event"]=="sensor_unavailable");CHECK(flat["events"].isNull());}

 report.shellyOnline=false;report.shelly="error";report.weather.available=false;CHECK(!deserializeJson(telemetry,mqttTelemetryJson(sensor.state(),report)));CHECK(telemetry["relay_on"].isNull());CHECK(telemetry["weather"].isNull());
 JsonDocument events;CHECK(!deserializeJson(events,mqttEventsJson(true,true,"connected",sensor.state(),report)));CHECK(events["events"].size()==1);CHECK(events["events"][0]["type"]=="shelly_changed");
 JsonDocument flatEvents;CHECK(!deserializeJson(flatEvents,mqttEventsJson(true,true,"connected",State{},report,true)));CHECK(flatEvents["sensor_event"]=="sensor_unavailable");CHECK(flatEvents["shelly_event"]=="shelly_changed");CHECK(flatEvents["shelly_online"]==false);CHECK(flatEvents["shelly_state"]=="error");
 CHECK(!deserializeJson(events,mqttEventsJson(true,false,"error",State{},report)));CHECK(events["events"][0]["type"]=="sensor_unavailable");

 State missing;missing.setpoint=NAN;CHECK(!deserializeJson(telemetry,mqttTelemetryJson(missing,report)));CHECK(telemetry["setpoint"].isNull());}

 {ConnectionManager m({},true,"http://localhost","operation-test");ScanBackend backend;Store store;m.open();
  JsonDocument login;login["code"]=m.accessCode();std::string body;serializeJson(login,body);auto token=json(m.api("POST","/api/login",body,""))["token"].as<std::string>();
  auto queued=json(m.api("POST","/api/wifi/scan","{}",token));auto first=queued["operation_id"].as<unsigned>();CHECK(first>0);
  auto path="/api/operations/"+std::to_string(first);CHECK(json(m.api("GET",path,"",token))["state"]=="pending");
  m.process(backend,store);auto result=json(m.api("GET",path,"",token));CHECK(result["state"]=="success");CHECK(result["count"]==1);
  backend.result={false,"Radio indisponible",{},-1};auto second=json(m.api("POST","/api/wifi/scan","{}",token))["operation_id"].as<unsigned>();CHECK(second!=first);
  m.process(backend,store);CHECK(m.report().wifi=="connected");CHECK(json(m.api("GET","/api/operations/"+std::to_string(second),"",token))["state"]=="error");
  CHECK(json(m.api("GET",path,"",token))["state"]=="success");
  auto third=json(m.api("POST","/api/wifi/scan","{}",token))["operation_id"].as<unsigned>();m.cancelWifi();m.process(backend,store);
  CHECK(json(m.api("GET","/api/operations/"+std::to_string(third),"",token))["state"]=="error");
  CHECK(m.api("GET","/api/operations/99999","",token).status==404);m.close();CHECK(m.api("GET",path,"",token).status==423);
 }

 {ConnectionManager m({},true,"http://localhost","scan-test");ScanBackend radio;Store disk;ConnectionWifiService ui(m,true);
  m.open();JsonDocument login;login["code"]=m.accessCode();std::string body;serializeJson(login,body);
  auto auth=json(m.api("POST","/api/login",body,""))["token"].as<std::string>();
  ui.scan(0);CHECK(!m.requestWifiScan());CHECK(m.api("POST","/api/wifi/scan","{}",auth).status==409);CHECK(json(m.api("GET","/api/wifi/networks","",auth))["state"]=="pending");
  m.process(radio,disk);ui.tick(1);CHECK(ui.status()==WifiStatus::Ready);CHECK(m.wifiNetworks().size()==1);
  CHECK(json(m.api("GET","/api/wifi/networks","",auth))["state"]=="ready");
  radio.result={false,"Radio indisponible",{},-1};ui.scan(2);m.process(radio,disk);ui.tick(3);
  CHECK(m.report().wifi=="connected");CHECK(ui.status()==WifiStatus::Failed);CHECK(m.wifiNetworks().empty());
  auto failed=json(m.api("GET","/api/wifi/networks","",auth));CHECK(failed["state"]=="error");CHECK(failed["detail"]=="Radio indisponible");
  radio.result={true,"Aucun reseau",{},-1};ui.scan(4);m.process(radio,disk);ui.tick(5);CHECK(ui.status()==WifiStatus::Ready);CHECK(m.wifiNetworks().empty());
  ui.scan(6);m.cancelWifi();m.process(radio,disk);ui.tick(7);CHECK(ui.status()==WifiStatus::Failed);CHECK(m.scanGeneration()==4);
 }

 ConnectionConfig c,next;std::string error;
 CHECK(mergeConfig(c,R"({"wifi":{"ssid":"Home","password":"secret123"},"shelly":{"host":"shelly.local","password":"private"}})",next,error));
 CHECK(configJson(next).find("secret123")==std::string::npos);CHECK(configJson(next,true).find("secret123")!=std::string::npos);
 c=next;CHECK(mergeConfig(c,R"({"wifi":{"password":""}})",next,error));CHECK(next.wifiPassword=="secret123");
 CHECK(!mergeConfig(c,R"({"shelly":{"host":"http://bad/rpc"}})",next,error));
 CHECK(!mergeConfig(c,R"({"shelly":{"relay_id":0.5}})",next,error));
 CHECK(!mergeConfig(c,R"({"mqtt":{"enabled":true,"host":"broker.local"}})",next,error));
 CHECK(!mergeConfig(c,R"({"wifi":{"clear_password":true}})",next,error));
 CHECK(mergeConfig(c,R"({"wifi":{"open":true}})",next,error));CHECK(next.wifiPassword.empty());
 CHECK(mqttTopicBase(c)=="thermostat/"+c.deviceId);
 CHECK(mergeConfig(c,R"({"mqtt":{"topic_prefix":"maison/salon/"}})",next,error));CHECK(next.mqttTopicPrefix=="maison/salon");CHECK(mqttTopicBase(next)=="maison/salon");
 ConnectionConfig restored;CHECK(mergeConfig({},configJson(next,true),restored,error));CHECK(restored.mqttTopicPrefix==next.mqttTopicPrefix);
 CHECK(mergeConfig(next,R"({"mqtt":{"topic_prefix":""}})",restored,error));CHECK(mqttTopicBase(restored)=="thermostat/"+restored.deviceId);
 CHECK(mergeConfig(c,R"({"mqtt":{"topic_prefix":"/cloud/device/"}})",next,error));CHECK(mqttTopicBase(next)=="/cloud/device");
 CHECK(!mergeConfig(c,R"({"mqtt":{"topic_prefix":"home/#"}})",next,error));CHECK(!mergeConfig(c,R"({"mqtt":{"topic_prefix":"home/+"}})",next,error));CHECK(!mergeConfig(c,R"({"mqtt":{"topic_prefix":"/"}})",next,error));CHECK(!mergeConfig(c,R"({"mqtt":{"topic_prefix":"line\nbreak"}})",next,error));
 CHECK(c.hostname=="thermostat");CHECK(mergeConfig(c,R"({"wifi":{"hostname":"thermostat-salon"}})",next,error));CHECK(next.hostname=="thermostat-salon");CHECK(next.deviceId==c.deviceId);
 CHECK(!mergeConfig(c,R"({"wifi":{"hostname":"-salon"}})",next,error));CHECK(!mergeConfig(c,R"({"wifi":{"hostname":"thermostat.local"}})",next,error));CHECK(!mergeConfig(c,R"({"wifi":{"hostname":"Salon"}})",next,error));
 CHECK(!mergeConfig(c,"[]",next,error));CHECK(!mergeConfig(c,"{",next,error));
 ConnectionManager manager(c,true,"http://localhost","test");Backend backend;Store store;
 CHECK(manager.api("GET","/api/config","","").status==423);manager.open();
 CHECK(manager.remainingSeconds()>590 && manager.remainingSeconds()<=600);
 CHECK(manager.accessCode().size()==4);CHECK(manager.accessCode().find_first_not_of("0123456789")==std::string::npos);CHECK(manager.networkPassword().empty());
 CHECK(manager.api("GET","/api/config","","").status==401);
 CHECK(manager.api("POST","/api/login",R"({"code":"bad"})","").status==401);
 JsonDocument login;login["code"]=manager.accessCode();std::string body;serializeJson(login,body);
 auto token=json(manager.api("POST","/api/login",body,""))["token"].as<std::string>();CHECK(token.size()==48);
 CHECK(manager.api("GET","/api/config","",token).body.find("private")==std::string::npos);
 CHECK(manager.api("PUT","/api/setpoint",R"({"setpoint":19.1})",token).status==422);
 CHECK(manager.api("PUT","/api/setpoint",R"({"setpoint":20.5})",token).status==202);CHECK(manager.takeSetpoint()==20.5);CHECK(!manager.takeSetpoint());
 CHECK(manager.api("PUT","/api/heating",R"({"enabled":"bad"})",token).status==422);
 CHECK(manager.api("PUT","/api/heating",R"({"enabled":false})",token).status==202);CHECK(manager.takeHeatingEnabled()==false);CHECK(!manager.takeHeatingEnabled());
 CHECK(manager.api("PUT","/api/heating",R"({"enabled":true})",token).status==202);CHECK(manager.takeHeatingEnabled()==true);
 CHECK(manager.api("PUT","/api/config",R"({"shelly":{"enabled":true}})",token).status==409);
 CHECK(manager.api("POST","/api/shelly/test","{}",token).status==202);manager.process(backend,store);
 CHECK(!manager.report().watchdogReady);CHECK(manager.api("PUT","/api/config",R"({"shelly":{"enabled":true}})",token).status==202);
 CHECK(manager.api("POST","/api/shelly/watchdog","{}",token).status==202);manager.process(backend,store);
 CHECK(manager.config().watchdogId==7);CHECK(backend.apPassword==manager.networkPassword());CHECK(backend.apPassword.empty());CHECK(manager.api("PUT","/api/config",R"({"shelly":{"enabled":true}})",token).status==202);
 manager.process(backend,store);CHECK(backend.last.shellyEnabled);CHECK(store.saved>0);
 // An unreachable, already enabled Shelly must not block unrelated settings.
 backend.online=false;manager.process(backend,store);
 CHECK(manager.api("PUT","/api/config",R"({"mqtt":{"port":1884,"tls":false}})",token).status==202);
 CHECK(manager.config().shellyEnabled);CHECK(manager.config().mqttPort==1884);
 backend.online=true;manager.process(backend,store);
 // Endpoint edits disarm instead of silently moving control to another radiator.
 CHECK(manager.api("PUT","/api/config",R"({"shelly":{"host":"other.local"}})",token).status==202);CHECK(!manager.config().shellyEnabled);
 CHECK(manager.api("POST","/api/wifi/scan","{}",token).status==202);
 // A newer configuration invalidates pending jobs, so old credentials aren't used.
 CHECK(manager.api("PUT","/api/config",R"({"mqtt":{"port":1883}})",token).status==202);int jobs=backend.jobs;manager.process(backend,store);CHECK(backend.jobs==jobs);
 backend.incoming=99;manager.process(backend,store);CHECK(!manager.takeSetpoint());backend.incoming=21.5;manager.process(backend,store);CHECK(manager.takeSetpoint()==21.5);
 manager.close();CHECK(manager.remainingSeconds()==0);CHECK(manager.api("GET","/api/config","",token).status==423);manager.open();CHECK(manager.api("GET","/api/config","",token).status==401);
 ConnectionManager limits(c,true,"a","b");limits.open();for(int i=0;i<5;i++)CHECK(limits.api("POST","/api/login",R"({"code":"bad"})","").status==401);CHECK(limits.api("POST","/api/login",body,"").status==429);
 ConnectionManager shared(c,true,"localhost","test");Backend sharedBackend;Store sharedStore;ConnectionWifiService sharedWifi(shared,true);
 sharedWifi.scan(0);CHECK(sharedWifi.status()==WifiStatus::Scanning);shared.process(sharedBackend,sharedStore);sharedWifi.tick(1);CHECK(sharedWifi.status()==WifiStatus::Ready);CHECK(sharedWifi.networks().size()==1);
 int before=sharedBackend.jobs;sharedWifi.scan(2);sharedWifi.cancel();shared.process(sharedBackend,sharedStore);CHECK(sharedBackend.jobs==before);
 CHECK(shared.requestWifiConnection({"Other",-50,true},"password123"));CHECK(shared.config().wifiSsid=="Other");
 {ConnectionConfig defaults;std::ifstream script(THERMOSTAT_TEST_PROJECT "/scripts/shelly-watchdog.js");std::stringstream contents;contents<<script.rdbuf();CHECK(contents.str()==watchdogCode(defaults));}
 Rpc rpc;ShellyLink shelly(rpc);c.shellyHost="test";c.watchdogId=3;c.shellyEnabled=false;rpc.code=watchdogCode(c);
 CHECK(shelly.test(c).ok);CHECK(rpc.calls.size()==2);CHECK(rpc.calls[0]=="Shelly.GetDeviceInfo");CHECK(rpc.calls[1]=="Switch.GetStatus");
 State state;state.sensorOnline=true;state.heatingRequested=true;ConnectionReport report;
 shelly.tick(c,state,report,0);CHECK(report.watchdogReady);CHECK(!rpc.output);
 c.shellyEnabled=true;shelly.tick(c,state,report,1);CHECK(!rpc.output);CHECK(report.actualRelay==false);
 state.heatingRequested=false;shelly.tick(c,state,report,5001);CHECK(rpc.output);CHECK(report.actualRelay==true);
 state.sensorOnline=false;shelly.tick(c,state,report,10001);CHECK(!rpc.output);
 state.manualHeating=true;state.heatingRequested=true;shelly.tick(c,state,report,10050);CHECK(!rpc.output);
 state.enabled=false;state.manualHeating=false;state.heatingRequested=false;shelly.tick(c,state,report,10100);CHECK(rpc.output);
 state.enabled=true;rpc.running=false;state.sensorOnline=true;state.heatingRequested=false;shelly.tick(c,state,report,15100);CHECK(!report.watchdogReady);CHECK(rpc.output);CHECK(report.shellyOnline);
 c.watchdogId=-1;state.heatingRequested=true;shelly.tick(c,state,report,15101);CHECK(!report.watchdogReady);CHECK(!rpc.output);CHECK(report.shellyOnline);
 c.watchdogId=3;
 rpc.fail=true;shelly.tick(c,state,report,20100);CHECK(!report.shellyOnline);CHECK(!report.actualRelay);
 rpc.fail=false;rpc.running=true;rpc.gen=1;CHECK(!shelly.test(c).ok);rpc.gen=3;
 auto installed=shelly.install(c);CHECK(installed.ok&&installed.watchdogId==3);CHECK(rpc.code.find("KVS")==std::string::npos);
 std::cout<<"Connection configuration, sessions, job revisions and Shelly safety checks passed\n";
}
