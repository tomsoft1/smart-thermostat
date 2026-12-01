#include "weather/Weather.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
namespace thermostat {
namespace {
std::string encode(const std::string& value){
 std::string out;char hex[4];for(unsigned char c:value){
  if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')out+=c;
  else{std::snprintf(hex,sizeof(hex),"%%%02X",c);out+=hex;}
 }return out;
}
bool number(JsonVariantConst value,double& out){if(!value.is<double>())return false;out=value.as<double>();return std::isfinite(out);}

}
std::string weatherDescription(int code){
 switch(code){case 0:return "Soleil";case 1:case 2:return "Eclaircies";case 3:return "Nuageux";case 45:case 48:return "Brouillard";case 51:case 53:case 55:case 56:case 57:return "Bruine";case 61:case 63:case 65:case 66:case 67:return "Pluie";case 71:case 73:case 75:case 77:case 85:case 86:return "Neige";case 80:case 81:case 82:return "Averses";case 95:case 96:case 97:case 99:return "Orage";default:return {};}
}
std::string weatherCaption(const WeatherSnapshot& value){
 if(value.state=="disabled")return {};
 if(!value.available)return "Meteo indisponible";
 char range[40];std::snprintf(range,sizeof(range),"  %.1f°C",value.temperature);
 return (value.stale?"~ ":"")+weatherDescription(value.code)+range;
}
bool WeatherService::search(const std::string& query,std::vector<WeatherLocation>& locations,std::string& error){
 locations.clear();if(query.size()<2||query.size()>80){error="Ville : 2 a 80 caracteres";return false;}
 std::string body;if(!transport_.get("https://geocoding-api.open-meteo.com/v1/search?name="+encode(query)+"&count=5&language=fr&format=json",body,error))return false;
 JsonDocument d;if(body.size()>16384||deserializeJson(d,body)||!d.is<JsonObject>()||d["error"]==true||(!d["results"].isNull()&&!d["results"].is<JsonArray>())){error="Reponse de recherche invalide";return false;}
 for(JsonObjectConst item:d["results"].as<JsonArrayConst>()){
  WeatherLocation location;location.name=item["name"]|"";location.region=item["admin1"]|"";location.country=item["country"]|"";
  if(location.name.empty()||location.name.size()>80||location.region.size()>100||location.country.size()>80||!number(item["latitude"],location.latitude)||!number(item["longitude"],location.longitude)||std::abs(location.latitude)>90||std::abs(location.longitude)>180)continue;
  locations.push_back(location);if(locations.size()==5)break;
 }
 error=locations.empty()?"Aucune ville trouvee":"Choisissez votre ville";return true;
}
const WeatherSnapshot& WeatherService::tick(const WeatherConfig& config,bool connected,int64_t epoch,uint32_t now){
 if(!(config==config_)){config_=config;snapshot_={};attempted_=false;}
 if(!config.enabled){snapshot_={};return snapshot_;}
 snapshot_.city=config.location.name;
 const bool fresh=snapshot_.updatedAt>0&&epoch>=snapshot_.updatedAt&&epoch-snapshot_.observedAt<1800&&snapshot_.observedAt<=epoch+300;
 snapshot_.available=fresh;
 if(snapshot_.dailyAvailable&&(epoch+snapshot_.utcOffset)/86400!=(snapshot_.forecastDay+snapshot_.utcOffset)/86400)snapshot_.dailyAvailable=false;
 if(!connected){snapshot_.state=fresh?"cached":"offline";snapshot_.stale=fresh;snapshot_.detail="Internet requis pour la meteo";return snapshot_;}
 if(epoch<1700000000){snapshot_.available=false;snapshot_.state="waiting";snapshot_.detail="Synchronisation de l'heure en cours";return snapshot_;}
 if(attempted_&&uint32_t(now-lastAttempt_)<retryMs_&&(fresh||snapshot_.state=="error"))return snapshot_;
 lastAttempt_=now;attempted_=true;retryMs_=600000;
 char coordinates[100];std::snprintf(coordinates,sizeof(coordinates),"latitude=%.6f&longitude=%.6f",config.location.latitude,config.location.longitude);
 std::string body,error;
 bool ok=transport_.get(std::string("https://api.open-meteo.com/v1/forecast?")+coordinates+"&current=temperature_2m,weather_code&daily=temperature_2m_min,temperature_2m_max&timezone=auto&timeformat=unixtime&forecast_days=1",body,error);
 JsonDocument d;WeatherSnapshot next;next.city=config.location.name;
 if(ok){
  ok=body.size()<=16384&&!deserializeJson(d,body)&&d.is<JsonObject>()&&d["error"]!=true;
  auto current=d["current"];
  if(ok)ok=current["time"].is<int64_t>()&&current["weather_code"].is<int>()&&number(current["temperature_2m"],next.temperature);
  if(ok){next.observedAt=current["time"];next.code=current["weather_code"];ok=next.temperature>=-100&&next.temperature<=70&&next.observedAt<=epoch+300&&epoch-next.observedAt<1800&&!weatherDescription(next.code).empty();}
  if(!ok)error="Meteo actuelle invalide";
 }
 if(ok){
  auto daily=d["daily"];
  if(d["utc_offset_seconds"].is<int>()&&daily["time"][0].is<int64_t>()&&number(daily["temperature_2m_min"][0],next.minimum)&&number(daily["temperature_2m_max"][0],next.maximum)){
   next.utcOffset=d["utc_offset_seconds"];next.forecastDay=daily["time"][0];
   next.dailyAvailable=std::abs(next.utcOffset)<=50400&&next.minimum>=-100&&next.maximum<=70&&next.minimum<=next.maximum&&(next.forecastDay+next.utcOffset)/86400==(epoch+next.utcOffset)/86400;
  }
 }
 if(ok){next.state="ready";next.detail="Meteo actuelle a jour";next.updatedAt=epoch;next.available=true;snapshot_=next;retryMs_=600000;}
 else{snapshot_.state=fresh?"cached":"error";snapshot_.available=fresh;snapshot_.stale=fresh;snapshot_.detail=error;}
 return snapshot_;
}
}
