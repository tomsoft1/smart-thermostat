#include "connection/Connection.h"
#include <algorithm>
#include <cctype>
namespace thermostat {
std::string configJson(const ConnectionConfig& c,bool secrets){
    JsonDocument d;auto w=d["wifi"].to<JsonObject>();w["ssid"]=c.wifiSsid;w["open"]=c.wifiOpen;
    auto s=d["shelly"].to<JsonObject>();s["host"]=c.shellyHost;s["port"]=c.shellyPort;s["relay_id"]=c.relayId;s["inverted"]=c.inverted;s["enabled"]=c.shellyEnabled;s["simulate"]=c.simulateShelly;s["watchdog_id"]=c.watchdogId;
    auto m=d["mqtt"].to<JsonObject>();m["host"]=c.mqttHost;m["port"]=c.mqttPort;m["username"]=c.mqttUser;m["tls"]=c.mqttTls;m["enabled"]=c.mqttEnabled;m["ca"]=c.mqttCa;m["device_id"]=c.deviceId;
    w["has_password"]=!c.wifiPassword.empty();s["has_password"]=!c.shellyPassword.empty();m["has_password"]=!c.mqttPassword.empty();
    if(secrets){w["password"]=c.wifiPassword;s["password"]=c.shellyPassword;m["password"]=c.mqttPassword;}
    std::string out;serializeJson(d,out);return out;
}
static bool hostValid(const std::string& host){
    return host.size()<=253 && (host.empty() || (std::isalnum(static_cast<unsigned char>(host.front())) && std::all_of(host.begin(),host.end(),[](unsigned char c){return std::isalnum(c)||c=='.'||c=='-'||c=='_';})));
}
bool mergeConfig(const ConnectionConfig& previous,const std::string& body,ConnectionConfig& c,std::string& error){
    error.clear();JsonDocument d;if(body.size()>12000 || deserializeJson(d,body) || !d.is<JsonObject>()){error="Objet JSON invalide";return false;}
    c=previous;
    auto text=[&](JsonObjectConst o,const char* key,std::string& out,size_t max,bool secret=false){
        if(!o[key].isNull()){
            if(!o[key].is<const char*>() || o[key].as<std::string>().size()>max || o[key].as<std::string>().find('\0')!=std::string::npos){error=std::string("Champ invalide : ")+key;return;}
            auto value=o[key].as<std::string>();if(!secret || !value.empty())out=value;
        }
    };
    auto boolean=[&](JsonObjectConst o,const char* key,bool& out){if(o[key].isNull())return;if(!o[key].is<bool>())error=std::string("Booleen attendu : ")+key;else out=o[key].as<bool>();};
    auto integer=[&](JsonObjectConst o,const char* key,int& out,int min,int max){if(o[key].isNull())return;if(!o[key].is<int>()||o[key].as<int>()<min||o[key].as<int>()>max)error=std::string("Entier invalide : ")+key;else out=o[key].as<int>();};
    for(const char* section:{"wifi","shelly","mqtt"})if(!d[section].isNull() && !d[section].is<JsonObject>()){error="Section invalide";return false;}
    auto w=d["wifi"].as<JsonObjectConst>();auto s=d["shelly"].as<JsonObjectConst>();auto m=d["mqtt"].as<JsonObjectConst>();
    text(w,"ssid",c.wifiSsid,32);text(w,"password",c.wifiPassword,63,true);boolean(w,"open",c.wifiOpen);
    text(s,"host",c.shellyHost,253);text(s,"password",c.shellyPassword,128,true);integer(s,"port",c.shellyPort,1,65535);integer(s,"relay_id",c.relayId,0,15);integer(s,"watchdog_id",c.watchdogId,-1,1000);boolean(s,"inverted",c.inverted);boolean(s,"enabled",c.shellyEnabled);boolean(s,"simulate",c.simulateShelly);
    text(m,"host",c.mqttHost,253);text(m,"username",c.mqttUser,128);text(m,"password",c.mqttPassword,256,true);text(m,"ca",c.mqttCa,8192);text(m,"device_id",c.deviceId,48);integer(m,"port",c.mqttPort,1,65535);boolean(m,"tls",c.mqttTls);boolean(m,"enabled",c.mqttEnabled);
    for(auto entry:{std::make_pair(w,&c.wifiPassword),std::make_pair(s,&c.shellyPassword),std::make_pair(m,&c.mqttPassword)}){
        if(!entry.first["clear_password"].isNull()){
            if(!entry.first["clear_password"].is<bool>())error="clear_password doit etre booleen";
            else if(entry.first["clear_password"].as<bool>())entry.second->clear();
        }
    }
    if(!error.empty())return false;
    if(c.wifiOpen)c.wifiPassword.clear();
    if(!c.wifiSsid.empty() && !c.wifiOpen && c.wifiPassword.size()<8)error="Mot de passe Wi-Fi : 8 a 63 caracteres";
    if(!hostValid(c.shellyHost)||!hostValid(c.mqttHost))error="Adresse : IP ou nom d'hote, sans http:// ni chemin";
    if(c.shellyEnabled && c.shellyHost.empty())error="Adresse Shelly manquante";
    if(c.deviceId.empty()||!std::all_of(c.deviceId.begin(),c.deviceId.end(),[](unsigned char ch){return std::isalnum(ch)||ch=='-'||ch=='_';}))error="Identifiant MQTT invalide";
    if(c.mqttEnabled && c.mqttHost.empty())error="Serveur MQTT manquant";
    if(c.mqttEnabled && c.mqttTls && c.mqttCa.find("-----BEGIN CERTIFICATE-----")==std::string::npos)error="Certificat CA PEM requis pour MQTT TLS";
    return error.empty();
}
std::string relayFingerprint(const ConnectionConfig& c){return c.shellyHost+":"+std::to_string(c.shellyPort)+":"+std::to_string(c.relayId)+":"+(c.inverted?"1":"0")+":"+(c.simulateShelly?"sim":"real")+":"+std::to_string(c.watchdogId);}
std::string watchdogMarker(const ConnectionConfig& c){return "// smart-thermostat-watchdog-v1 relay="+std::to_string(c.relayId)+" fallback="+(c.inverted?"0":"1");}
std::string watchdogCode(const ConnectionConfig& c){
    return watchdogMarker(c)+R"JS(
let seen = Shelly.getComponentStatus("sys").uptime;
Timer.set(5000, true, function () {
  let now = Shelly.getComponentStatus("sys").uptime;
  if (now - seen > 45) Shelly.call("Switch.Set", {id: )JS"+std::to_string(c.relayId)+", on: "+(c.inverted?"false":"true")+R"JS(});
});
)JS";
}
}
