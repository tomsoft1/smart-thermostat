#include "connection/ShellyLink.h"
#include "connection/ConnectionWifiService.h"
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <iostream>
#include <map>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)
class Store:public ConfigStore {public:bool save(const ConnectionConfig&)override{saved++;return true;}int saved=0;};
class Backend:public ConnectionBackend {
public:
 bool simulated()const override{return true;}std::string address()const override{return "http://localhost";}
 void provisioning(bool active,const std::string&)override{provisioned=active;}
 JobResult run(const ConnectionJob& job)override{jobs++;if(job.kind=="shelly_watchdog"){ready=true;return {true,"Watchdog installe",{},7};}return {true,"Test reussi",{{"SSID",-42,true}},-1};}
 ConnectionReport tick(const ConnectionConfig& c,const State&)override{ConnectionReport r;r.watchdogReady=ready;r.shellyOnline=online;r.shelly="connected";last=c;return r;}
 std::optional<double> takeMqttSetpoint()override{auto result=incoming;incoming.reset();return result;}
 bool provisioned=false,ready=false,online=true;int jobs=0;ConnectionConfig last;std::optional<double> incoming;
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
 ConnectionConfig c,next;std::string error;
 CHECK(mergeConfig(c,R"({"wifi":{"ssid":"Home","password":"secret123"},"shelly":{"host":"shelly.local","password":"private"}})",next,error));
 CHECK(configJson(next).find("secret123")==std::string::npos);CHECK(configJson(next,true).find("secret123")!=std::string::npos);
 c=next;CHECK(mergeConfig(c,R"({"wifi":{"password":""}})",next,error));CHECK(next.wifiPassword=="secret123");
 CHECK(!mergeConfig(c,R"({"shelly":{"host":"http://bad/rpc"}})",next,error));
 CHECK(!mergeConfig(c,R"({"shelly":{"relay_id":0.5}})",next,error));
 CHECK(!mergeConfig(c,R"({"mqtt":{"enabled":true,"host":"broker.local"}})",next,error));
 CHECK(!mergeConfig(c,R"({"wifi":{"clear_password":true}})",next,error));
 CHECK(mergeConfig(c,R"({"wifi":{"open":true}})",next,error));CHECK(next.wifiPassword.empty());
 CHECK(!mergeConfig(c,"[]",next,error));CHECK(!mergeConfig(c,"{",next,error));
 ConnectionManager manager(c,true,"http://localhost","test");Backend backend;Store store;
 CHECK(manager.api("GET","/api/config","","").status==423);manager.open();
 CHECK(manager.api("GET","/api/config","","").status==401);
 CHECK(manager.api("POST","/api/login",R"({"code":"bad"})","").status==401);
 JsonDocument login;login["code"]=manager.accessCode();std::string body;serializeJson(login,body);
 auto token=json(manager.api("POST","/api/login",body,""))["token"].as<std::string>();CHECK(token.size()==48);
 CHECK(manager.api("GET","/api/config","",token).body.find("private")==std::string::npos);
 CHECK(manager.api("PUT","/api/setpoint",R"({"setpoint":19.1})",token).status==422);
 CHECK(manager.api("PUT","/api/setpoint",R"({"setpoint":20.5})",token).status==202);CHECK(manager.takeSetpoint()==20.5);CHECK(!manager.takeSetpoint());
 CHECK(manager.api("PUT","/api/config",R"({"shelly":{"enabled":true}})",token).status==409);
 CHECK(manager.api("POST","/api/shelly/watchdog","{}",token).status==202);manager.process(backend,store);
 CHECK(manager.config().watchdogId==7);CHECK(manager.api("PUT","/api/config",R"({"shelly":{"enabled":true}})",token).status==202);
 manager.process(backend,store);CHECK(backend.last.shellyEnabled);CHECK(store.saved>0);
 // Endpoint edits disarm instead of silently moving control to another radiator.
 CHECK(manager.api("PUT","/api/config",R"({"shelly":{"host":"other.local"}})",token).status==202);CHECK(!manager.config().shellyEnabled);
 CHECK(manager.api("POST","/api/wifi/scan","{}",token).status==202);
 // A newer configuration invalidates pending jobs, so old credentials aren't used.
 CHECK(manager.api("PUT","/api/config",R"({"mqtt":{"port":1883}})",token).status==202);int jobs=backend.jobs;manager.process(backend,store);CHECK(backend.jobs==jobs);
 backend.incoming=99;manager.process(backend,store);CHECK(!manager.takeSetpoint());backend.incoming=21.5;manager.process(backend,store);CHECK(manager.takeSetpoint()==21.5);
 manager.close();CHECK(manager.api("GET","/api/config","",token).status==423);manager.open();CHECK(manager.api("GET","/api/config","",token).status==401);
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
 rpc.running=false;shelly.tick(c,state,report,15001);CHECK(!report.watchdogReady);
 rpc.fail=true;shelly.tick(c,state,report,20001);CHECK(!report.shellyOnline);CHECK(!report.actualRelay);
 rpc.fail=false;rpc.running=true;rpc.gen=1;CHECK(!shelly.test(c).ok);rpc.gen=3;
 auto installed=shelly.install(c);CHECK(installed.ok&&installed.watchdogId==3);CHECK(rpc.code.find("KVS")==std::string::npos);
 std::cout<<"Connection configuration, sessions, job revisions and Shelly safety checks passed\n";
}
