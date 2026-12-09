#include "connection/ShellyLink.h"
namespace thermostat {
bool ShellyLink::verify(const ConnectionConfig& c,std::string& error){
 if(c.watchdogId<0){error="Watchdog non installe";return false;}
 JsonDocument p,r;p["id"]=c.watchdogId;
 if(!rpc_.call(c,"Script.GetCode",p,r,error))return false;
 if(r["data"].as<std::string>()!=watchdogCode(c) || (r["left"]|0)!=0){error="Le code du watchdog ne correspond pas au relais";return false;}
 if(!rpc_.call(c,"Script.GetStatus",p,r,error))return false;
 if(!(r["running"]|false)){error="Watchdog arrete";return false;}return true;
}
JobResult ShellyLink::test(const ConnectionConfig& c){
 JsonDocument p,r;std::string error;
 if(!rpc_.call(c,"Shelly.GetDeviceInfo",p,r,error))return {false,error,{},-1};
 if((r["gen"]|0)<2)return {false,"Shelly Gen2/Gen3 requis",{},-1};
 std::string name=r["id"]|"Shelly";p["id"]=c.relayId;
 if(!rpc_.call(c,"Switch.GetStatus",p,r,error)||!r["output"].is<bool>())return {false,error.empty()?"Etat du relais invalide":error,{},-1};
 first_=true;return {true,"Shelly joignable : "+name,{},-1};
}
JobResult ShellyLink::install(const ConnectionConfig& c){
 auto tested=test(c);if(!tested.ok)return tested;JsonDocument p,r;std::string error;int id=-1;
 if(!rpc_.call(c,"Script.List",p,r,error))return {false,error,{},-1};
 for(JsonObject item:r["scripts"].as<JsonArray>())if(item["name"].as<std::string>()=="Smart Thermostat watchdog")id=item["id"]|(-1);
 if(id<0){p["name"]="Smart Thermostat watchdog";if(!rpc_.call(c,"Script.Create",p,r,error))return {false,error,{},-1};id=r["id"]|(-1);}
 if(id<0)return {false,"Impossible de creer le watchdog",{},-1};
 p.clear();p["id"]=id;
 // Stop only this application's own script before replacing it.
 if(!rpc_.call(c,"Script.GetStatus",p,r,error))return {false,error,{},-1};
 if((r["running"]|false) && !rpc_.call(c,"Script.Stop",p,r,error))return {false,error,{},-1};
 p["code"]=watchdogCode(c);p["append"]=false;
 if(!rpc_.call(c,"Script.PutCode",p,r,error))return {false,error,{},-1};
 p.clear();p["id"]=id;p["config"]["enable"]=true;
 if(!rpc_.call(c,"Script.SetConfig",p,r,error))return {false,error,{},-1};
 p.clear();p["id"]=id;if(!rpc_.call(c,"Script.Start",p,r,error))return {false,error,{},-1};
 ConnectionConfig installed=c;installed.watchdogId=id;
 if(!verify(installed,error))return {false,error,{},-1};
 first_=true;return {true,"Watchdog installe et actif",{},id};
}
void ShellyLink::tick(const ConnectionConfig& c,const State& state,ConnectionReport& report,uint32_t now){
 const bool stateChanged=state.sensorOnline!=prevSensor_||state.enabled!=prevEnabled_||state.manualHeating!=prevManual_||state.heatingRequested!=prevHeat_;
 const bool changed=relayFingerprint(c)!=relayFingerprint(previous_)||c.shellyEnabled!=previous_.shellyEnabled||(c.shellyEnabled&&stateChanged);
 if(!first_ && !changed && uint32_t(now-lastPoll_)<5000)return;
 first_=false;lastPoll_=now;
 prevSensor_=state.sensorOnline;prevEnabled_=state.enabled;prevManual_=state.manualHeating;prevHeat_=state.heatingRequested;
 if(wasEnabled_ && (!c.shellyEnabled||relayFingerprint(c)!=relayFingerprint(previous_))){
     JsonDocument p,r;std::string ignored;p["id"]=previous_.relayId;p["on"]=!previous_.inverted;rpc_.call(previous_,"Switch.Set",p,r,ignored);
 }
 previous_=c;wasEnabled_=false;
 if(c.shellyHost.empty()){report.shelly="idle";report.shellyOnline=false;report.watchdogReady=false;report.actualRelay.reset();return;}
 JsonDocument p,r;std::string error;p["id"]=c.relayId;
 auto failed=[&]{report.shelly="error";report.shellyDetail=error;report.shellyOnline=false;report.watchdogReady=false;report.actualRelay.reset();};
 if(!rpc_.call(c,"Switch.GetStatus",p,r,error)||!r["output"].is<bool>()){if(error.empty())error="Reponse relais invalide";failed();return;}
 report.actualRelay=r["output"].as<bool>();report.shellyOnline=true;report.shelly="connected";
 report.watchdogReady=verify(c,error);
 report.shellyDetail=report.watchdogReady?"Relais verifie / watchdog actif":"Relais joignable / watchdog facultatif inactif";
 if(!c.shellyEnabled)return;
 if(report.watchdogReady){
  p.clear();p["id"]=c.watchdogId;p["code"]="seen = Shelly.getComponentStatus('sys').uptime;";
  if(!rpc_.call(c,"Script.Eval",p,r,error))report.watchdogReady=false;
 }
 const bool active=state.sensorOnline||state.manualHeating;
 const bool relay=!state.enabled?c.inverted:active?(c.inverted?!state.heatingRequested:state.heatingRequested):!c.inverted;
 if(report.actualRelay!=relay){p.clear();p["id"]=c.relayId;p["on"]=relay;if(!rpc_.call(c,"Switch.Set",p,r,error)){failed();return;}}
 p.clear();p["id"]=c.relayId;if(!rpc_.call(c,"Switch.GetStatus",p,r,error)||!r["output"].is<bool>()||r["output"].as<bool>()!=relay){if(error.empty())error="Le relais ne confirme pas la commande";failed();return;}
 report.actualRelay=relay;report.shellyDetail="Regulation active / relais confirme";wasEnabled_=true;
}
}
