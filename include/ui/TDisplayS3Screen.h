#pragma once
#include "Thermostat.h"
#include "WifiSetup.h"
#include "weather/Weather.h"
#include <lvgl.h>
namespace thermostat {
class TDisplayS3Screen final:public Display {
public:
 void create(lv_obj_t* parent,int width,WifiSetup& wifi);
 void render(const State&) override;void renderWeather(const WeatherSnapshot&);
 bool rotate(int steps){return wifi_->rotate(steps);}
 void press(){wifi_->press();}
private:
 WifiSetup* wifi_=nullptr;
 lv_obj_t *home_=nullptr,*portal_=nullptr,*ambient_=nullptr,*target_=nullptr,*humidity_=nullptr,*status_=nullptr,*network_=nullptr,*weather_=nullptr,*body_=nullptr,*code_=nullptr;
};
}
