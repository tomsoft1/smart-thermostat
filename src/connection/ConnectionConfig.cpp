#include "connection/Connection.h"
#include <algorithm>
#include <cctype>
#include <cmath>
namespace thermostat {
void mqttWeatherJson(JsonObject w,const WeatherSnapshot& weather){
 w["temperature"]=weather.temperature;w["condition"]=weatherDescription(weather.code);
}
std::string mqttEventsJson(bool sensorBefore,bool shellyBefore,const std::string& stateBefore,const State& state,const ConnectionReport& report,bool flat){
 JsonDocument d;
 if(flat){
  if(sensorBefore!=state.sensorOnline)d["sensor_event"]=state.sensorOnline?"sensor_restored":"sensor_unavailable";
  if(shellyBefore!=report.shellyOnline||stateBefore!=report.shelly){d["shelly_event"]="shelly_changed";d["shelly_online"]=report.shellyOnline;d["shelly_state"]=report.shelly;}
  if(d.size()==0)return {};std::string out;serializeJson(d,out);return out;
 }
 auto events=d["events"].to<JsonArray>();
 if(sensorBefore!=state.sensorOnline){auto e=events.add<JsonObject>();e["type"]=state.sensorOnline?"sensor_restored":"sensor_unavailable";}
 if(shellyBefore!=report.shellyOnline||stateBefore!=report.shelly){auto e=events.add<JsonObject>();e["type"]="shelly_changed";e["online"]=report.shellyOnline;e["state"]=report.shelly;}
 if(events.size()==0)return {};std::string out;serializeJson(d,out);return out;
}
std::string mqttTelemetryJson(const State& state,const ConnectionReport& report){
 JsonDocument d;
 if(state.sensorOnline&&state.measurement){d["temperature"]=state.measurement->temperature;d["humidity"]=state.measurement->humidity;}
 if(std::isfinite(state.setpoint))d["setpoint"]=state.setpoint;
 d["mode"]=modeName(state.mode);
 d["heating_requested"]=state.heatingRequested;
 if(report.shellyOnline&&report.actualRelay.has_value())d["relay_on"]=*report.actualRelay;
 if(report.weather.available&&!report.weather.stale){
  d["weather_temperature"]=report.weather.temperature;
  d["weather_condition"]=weatherDescription(report.weather.code);
 }
 std::string payload;serializeJson(d,payload);return payload;
}
bool mqttTelemetryOnly(const ConnectionConfig& c){return c.mqttHost=="mqtt.opensensorcloud.com";}

std::string mqttTopicBase(const ConnectionConfig& c){return c.mqttTopicPrefix.empty()?"thermostat/"+c.deviceId:c.mqttTopicPrefix;}
std::string configJson(const ConnectionConfig& c,bool secrets){
    JsonDocument d;auto w=d["wifi"].to<JsonObject>();w["ssid"]=c.wifiSsid;w["hostname"]=c.hostname;w["open"]=c.wifiOpen;
    auto s=d["shelly"].to<JsonObject>();s["host"]=c.shellyHost;s["port"]=c.shellyPort;s["relay_id"]=c.relayId;s["inverted"]=c.inverted;s["enabled"]=c.shellyEnabled;s["simulate"]=c.simulateShelly;s["watchdog_id"]=c.watchdogId;
    auto m=d["mqtt"].to<JsonObject>();m["host"]=c.mqttHost;m["port"]=c.mqttPort;m["username"]=c.mqttUser;m["tls"]=c.mqttTls;m["enabled"]=c.mqttEnabled;m["ca"]=c.mqttCa;m["device_id"]=c.deviceId;m["topic_prefix"]=c.mqttTopicPrefix;m["effective_topic_prefix"]=mqttTopicBase(c);
    auto weather=d["weather"].to<JsonObject>();weather["enabled"]=c.weather.enabled;weather["city"]=c.weather.location.name;weather["region"]=c.weather.location.region;weather["country"]=c.weather.location.country;weather["latitude"]=c.weather.location.latitude;weather["longitude"]=c.weather.location.longitude;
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
    for(const char* section:{"wifi","shelly","mqtt","weather"})if(!d[section].isNull() && !d[section].is<JsonObject>()){error="Section invalide";return false;}
    auto w=d["wifi"].as<JsonObjectConst>();auto s=d["shelly"].as<JsonObjectConst>();auto m=d["mqtt"].as<JsonObjectConst>();
    text(w,"hostname",c.hostname,63);text(w,"ssid",c.wifiSsid,32);text(w,"password",c.wifiPassword,63,true);boolean(w,"open",c.wifiOpen);
    text(s,"host",c.shellyHost,253);text(s,"password",c.shellyPassword,128,true);integer(s,"port",c.shellyPort,1,65535);integer(s,"relay_id",c.relayId,0,15);integer(s,"watchdog_id",c.watchdogId,-1,1000);boolean(s,"inverted",c.inverted);boolean(s,"enabled",c.shellyEnabled);boolean(s,"simulate",c.simulateShelly);
    text(m,"host",c.mqttHost,253);text(m,"username",c.mqttUser,128);text(m,"password",c.mqttPassword,256,true);text(m,"ca",c.mqttCa,8192);text(m,"device_id",c.deviceId,48);text(m,"topic_prefix",c.mqttTopicPrefix,192);integer(m,"port",c.mqttPort,1,65535);boolean(m,"tls",c.mqttTls);boolean(m,"enabled",c.mqttEnabled);
    auto weather=d["weather"].as<JsonObjectConst>();
    boolean(weather,"enabled",c.weather.enabled);text(weather,"city",c.weather.location.name,80);text(weather,"region",c.weather.location.region,100);text(weather,"country",c.weather.location.country,80);
    for(auto entry:{std::make_pair("latitude",&c.weather.location.latitude),std::make_pair("longitude",&c.weather.location.longitude)})if(!weather[entry.first].isNull()){
        if(!weather[entry.first].is<double>()||!std::isfinite(weather[entry.first].as<double>()))error="Coordonnees meteo invalides";else *entry.second=weather[entry.first].as<double>();
    }
    if(std::abs(c.weather.location.latitude)>90||std::abs(c.weather.location.longitude)>180)error="Coordonnees meteo hors limites";
    if(c.weather.location.name!=previous.weather.location.name&&(!weather["latitude"].is<double>()||!weather["longitude"].is<double>()))error="Selectionner une ville avec ses coordonnees";
    if(c.weather.enabled&&c.weather.location.name.empty())error="Choisir une ville pour la meteo";
    for(auto entry:{std::make_pair(w,&c.wifiPassword),std::make_pair(s,&c.shellyPassword),std::make_pair(m,&c.mqttPassword)}){
        if(!entry.first["clear_password"].isNull()){
            if(!entry.first["clear_password"].is<bool>())error="clear_password doit etre booleen";
            else if(entry.first["clear_password"].as<bool>())entry.second->clear();
        }
    }
    if(!error.empty())return false;
    if(c.hostname.empty()||c.hostname.front()=='-'||c.hostname.back()=='-'||!std::all_of(c.hostname.begin(),c.hostname.end(),[](unsigned char ch){return (ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||ch=='-';})){error="Nom local : lettres minuscules, chiffres et tirets, sans .local";return false;}
    if(!m["topic_prefix"].isNull()&&error.empty()){
        auto& prefix=c.mqttTopicPrefix;const bool supplied=!prefix.empty();
        while(!prefix.empty()&&std::isspace(static_cast<unsigned char>(prefix.front())))prefix.erase(prefix.begin());
        while(!prefix.empty()&&(std::isspace(static_cast<unsigned char>(prefix.back()))||prefix.back()=='/'))prefix.pop_back();
        if((supplied&&prefix.empty())||std::any_of(prefix.begin(),prefix.end(),[](unsigned char ch){return ch=='+'||ch=='#'||ch<32||ch==127;}))error="Prefixe MQTT invalide : sans +, # ni caracteres de controle";
    }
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
