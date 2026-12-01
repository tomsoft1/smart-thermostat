#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace thermostat {
struct WeatherLocation {
 std::string name,region,country;
 double latitude=0,longitude=0;
};
struct WeatherConfig {
 bool enabled=false;
 WeatherLocation location;
 bool operator==(const WeatherConfig& other)const{return enabled==other.enabled&&location.name==other.location.name&&location.latitude==other.location.latitude&&location.longitude==other.location.longitude;}
};
struct WeatherSnapshot {
 std::string state="disabled",detail="Meteo desactivee",city;
 bool available=false,stale=false;
 int code=-1,utcOffset=0;
 double temperature=0;
 double minimum=0,maximum=0;bool dailyAvailable=false;int64_t forecastDay=0;
 int64_t observedAt=0,updatedAt=0;
};
class WeatherTransport {
public:virtual ~WeatherTransport()=default;
 virtual bool get(const std::string& url,std::string& body,std::string& error)=0;
};
std::string weatherDescription(int code);
std::string weatherCaption(const WeatherSnapshot& value);
class WeatherService {
public:
 explicit WeatherService(WeatherTransport& transport):transport_(transport){}
 bool search(const std::string& query,std::vector<WeatherLocation>& locations,std::string& error);
 const WeatherSnapshot& tick(const WeatherConfig& config,bool connected,int64_t epoch,uint32_t now);
private:
 WeatherTransport& transport_;WeatherConfig config_;WeatherSnapshot snapshot_;
 bool attempted_=false;uint32_t lastAttempt_=0,retryMs_=0;
};
}
