#include "weather/Weather.h"
#include "connection/Connection.h"
#include <cstdlib>
#include <iostream>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)
class Http:public WeatherTransport {
public:
 std::string body,url;bool ok=true;int calls=0;
 bool get(const std::string& value,std::string& out,std::string& error)override{calls++;url=value;out=body;if(!ok)error="Pas de reseau";return ok;}
};
int main(){
 Http http;WeatherService service(http);std::vector<WeatherLocation> places;std::string error;
 http.body=R"({"results":[{"name":"Paris","admin1":"Ile-de-France","country":"France","latitude":48.85,"longitude":2.35},{"name":"Paris","country":"Etats-Unis","latitude":33.66,"longitude":-95.55}]})";
 CHECK(service.search("Paris, France",places,error));CHECK(places.size()==2);CHECK(http.url.find("Paris%2C%20France")!=std::string::npos);CHECK(!service.search("P",places,error));
 http.body=R"({"results":[{"name":"Bad","latitude":999,"longitude":0}]})";CHECK(service.search("Bad",places,error));CHECK(places.empty());
 ConnectionConfig config,loaded;CHECK(mergeConfig(config,R"({"weather":{"enabled":true,"city":"Paris","country":"France","latitude":48.85,"longitude":2.35}})",loaded,error));
 config=loaded;CHECK(mergeConfig({},configJson(config,true),loaded,error));CHECK(loaded.weather==config.weather);
 CHECK(!mergeConfig(config,R"({"weather":{"latitude":91}})",loaded,error));CHECK(!mergeConfig({},R"({"weather":{"enabled":true}})",loaded,error));CHECK(!mergeConfig(config,R"({"weather":{"longitude":"0"}})",loaded,error));
 constexpr int64_t epoch=1796126400;
 http.body=std::string("{\"current\":{\"time\":")+std::to_string(epoch)+",\"weather_code\":3,\"temperature_2m\":12.5}}";
 int calls=http.calls;
 CHECK(!service.tick(config.weather,false,epoch,0).available);
 CHECK(!service.tick(config.weather,true,0,1).available);CHECK(http.calls==calls);
 auto current=service.tick(config.weather,true,epoch,2);CHECK(current.available);CHECK(current.temperature==12.5);CHECK(weatherCaption(current)=="Nuageux  12.5°C");CHECK(http.calls==calls+1);
 CHECK(http.url.find("current=temperature_2m,weather_code")!=std::string::npos);CHECK(http.url.find("daily=temperature_2m_min,temperature_2m_max")!=std::string::npos);
 CHECK(!current.dailyAvailable);
 http.body=std::string("{\"utc_offset_seconds\":0,\"current\":{\"time\":")+std::to_string(epoch)+",\"weather_code\":3,\"temperature_2m\":12.5},\"daily\":{\"time\":["+std::to_string(epoch-43200)+"],\"temperature_2m_min\":[8],\"temperature_2m_max\":[14]}}";
 service.tick(config.weather,true,epoch+599,600001);CHECK(http.calls==calls+1);
 service.tick(config.weather,true,epoch+600,600002);CHECK(http.calls==calls+2);CHECK(service.tick(config.weather,true,epoch+600,600003).dailyAvailable);
 http.ok=false;auto failed=service.tick(config.weather,true,epoch+1200,1200002);CHECK(failed.available&&failed.stale);
 int attempts=http.calls;service.tick(config.weather,true,epoch+1201,1201002);CHECK(http.calls==attempts);
 CHECK(!service.tick(config.weather,false,epoch+1800,1800002).available);
 auto other=config.weather;other.location.name="Lyon";CHECK(!service.tick(other,false,epoch,2000002).available);
 http.ok=true;http.body=R"({"current":{"time":0,"weather_code":0,"temperature_2m":null}})";
 CHECK(!service.tick(other,true,epoch,2000003).available);
 other.enabled=false;CHECK(weatherCaption(service.tick(other,true,epoch,2000004)).empty());
 CHECK(weatherDescription(95)=="Orage");CHECK(weatherDescription(999).empty());
 std::cout<<"Current weather: 10 minute refresh, validation, outage and town changes passed\n";
}
