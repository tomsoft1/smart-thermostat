#pragma once
#include "Thermostat.h"
#include "WifiSetup.h"
#include <lvgl.h>
#include <array>
namespace thermostat {
class ThermostatScreen final : public Display {
public:
    void create(lv_obj_t* parent, int diameter, WifiSetup& wifi);
    void render(const State& state) override;
    void press();
    bool rotate(int steps); // consumed by menu, otherwise adjust controller
private:
    static void clicked(lv_event_t* event);
    void renderMenu();
    void marker(lv_obj_t* obj, double temperature, int radius);
    std::array<lv_obj_t*,13> wheel_{};
    WifiSetup* wifi_=nullptr;
    int diameter_=0;
    lv_obj_t *face_=nullptr, *ambient_=nullptr, *target_=nullptr,
             *humidity_=nullptr, *heating_=nullptr, *menu_=nullptr,
             *setArc_=nullptr,*actualArc_=nullptr,*setMarker_=nullptr,*actualMarker_=nullptr,
             *wifiLabel_=nullptr,*menuTitle_=nullptr,*menuBody_=nullptr,*menuChoice_=nullptr,*menuHelp_=nullptr;
};
}
