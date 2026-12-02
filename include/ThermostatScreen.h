#pragma once
#include "Thermostat.h"
#include "WifiSetup.h"
#include <lvgl.h>
#include "weather/Weather.h"

namespace thermostat {
class ThermostatScreen final : public Display {
public:
    void create(lv_obj_t* parent, int diameter, WifiSetup& wifi);
    void render(const State& state) override;
    void renderWeather(const WeatherSnapshot& value);
    void press();
    bool rotate(int steps);
private:
    static void clicked(lv_event_t* event);
    void createDial();
    static void drawWeatherIcon(lv_event_t* event);
    int weatherCode_=-1,weatherWidth_=0;
    lv_image_dsc_t dialImage_{};
    double lastSetpoint_=-1000;
    uint32_t setpointHighlightUntil_=0;
    bool weatherVisible_=false,wifiPulsing_=false;
    int lastHeatingVisual_=-1;
    void positionSetpoint(bool weatherVisible);
    void renderMenu();
    void animateMenu(int direction);
    void marker(lv_obj_t* obj, double temperature, int radius);
    void createKeyboard();
    void setKeyboardMode(int mode);
    static void keyboardTouch(lv_event_t* event);
    void activateKey(uint32_t id);
    uint32_t keyAt(lv_point_t point) const;
    void previewKey(uint32_t id);
    bool keyboardPressed_=false;
    uint32_t previewId_=LV_BUTTONMATRIX_BUTTON_NONE;
    static void passwordChanged(lv_event_t* event);
    int keyboardMode_=0;
    lv_obj_t *keyboard_=nullptr,*passwordInput_=nullptr,*keyPreview_=nullptr;
    WifiSetup* wifi_=nullptr;
    int diameter_=0,lastPage_=-1;
    lv_obj_t *weatherPanel_=nullptr,*weatherSummary_=nullptr,*weatherDaily_=nullptr,*weatherIcon_=nullptr,*face_=nullptr,*ambient_=nullptr,*setpointCaption_=nullptr,*target_=nullptr,
             *heatingBadge_=nullptr,*heating_=nullptr,*menu_=nullptr,*actualArc_=nullptr,*setMarker_=nullptr,
             *actualMarker_=nullptr,*wifiRow_=nullptr,*wifiDot_=nullptr,*wifiLabel_=nullptr,*menuTitle_=nullptr,
             *menuBody_=nullptr,*menuChoice_=nullptr,*menuHelp_=nullptr,
             *menuPrevious_=nullptr,*menuNext_=nullptr,*selectedRow_=nullptr;
};
}
