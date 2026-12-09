#pragma once
#include "Thermostat.h"
#include "WifiSetup.h"
#include "weather/Weather.h"
#include <lvgl.h>

namespace thermostat {
class TDisplayS3Screen final : public Display {
public:
    void create(lv_obj_t* parent, int width, WifiSetup& wifi);
    void render(const State&) override;
    void renderWeather(const WeatherSnapshot&);
    void renderShelly(bool configured, bool enabled, bool online);
    bool rotate(int steps);
    void press() { wifi_->press(); }
private:
    static void drawWeatherIcon(lv_event_t* event);
    WifiSetup* wifi_ = nullptr;
    lv_image_dsc_t dialImage_{};
    double lastSetpoint_ = -1000.0;
    double lastAmbient_ = -1000.0;
    uint32_t setpointHighlightUntil_ = 0;
    int lastHeatingVisual_ = -1;
    int lastWifiVisual_ = -1;
    int lastSensorOnline_ = -1;
    int weatherCode_ = -1;
    bool shellyKnown_ = false, shellyConfigured_ = false, shellyEnabled_ = false, shellyOnline_ = false;
    lv_obj_t *home_ = nullptr, *portal_ = nullptr;
    lv_obj_t *face_ = nullptr, *actualArc_ = nullptr, *setMarker_ = nullptr, *actualMarker_ = nullptr;
    lv_obj_t *setpointCaption_ = nullptr, *target_ = nullptr, *heatingBadge_ = nullptr, *heating_ = nullptr;
    lv_obj_t *wifiDot_ = nullptr, *network_ = nullptr, *hint_ = nullptr;
    lv_obj_t *ambient_ = nullptr, *humidity_ = nullptr;
    lv_obj_t *weatherIcon_ = nullptr, *weatherTemp_ = nullptr, *weatherDesc_ = nullptr, *weatherDaily_ = nullptr;
    lv_obj_t *portalTitle_ = nullptr, *body_ = nullptr, *code_ = nullptr, *portalHelp_ = nullptr;
};
}
