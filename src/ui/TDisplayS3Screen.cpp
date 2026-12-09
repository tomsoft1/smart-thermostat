#include "ui/TDisplayS3Screen.h"
#include "ui/ThermostatStyle.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace thermostat {
namespace {
constexpr int kDialSize = 162;

lv_obj_t* makeLabel(lv_obj_t* parent, const char* initial, int x, int y, int w, const lv_font_t* font, uint32_t color, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
    auto* label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    if (w > 0) lv_obj_set_width(label, w);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_label_set_text(label, initial);
    return label;
}

void setText(lv_obj_t* label, const char* value) {
    if (std::strcmp(lv_label_get_text(label), value) != 0) {
        lv_label_set_text(label, value);
    }
}

lv_obj_t* makeContainer(lv_obj_t* parent, int x, int y, int w, int h) {
    auto* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

lv_obj_t* makeCard(lv_obj_t* parent, int x, int y, int w, int h, uint32_t borderColor = style::kCardBorder, int radius = 12) {
    auto* card = makeContainer(parent, x, y, w, h);
    lv_obj_set_style_bg_color(card, lv_color_hex(style::kInk), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(borderColor), 0);
    lv_obj_set_style_radius(card, radius, 0);
    return card;
}
} // namespace

void TDisplayS3Screen::drawWeatherIcon(lv_event_t* event) {
    auto* self = static_cast<TDisplayS3Screen*>(lv_event_get_user_data(event));
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target_obj(event), &bounds);
    style::drawWeatherIcon(lv_event_get_layer(event), bounds, self->weatherCode_);
}

void TDisplayS3Screen::create(lv_obj_t* parent, int, WifiSetup& wifi) {
    wifi_ = &wifi;
    lv_obj_set_style_bg_color(parent, lv_color_hex(style::kScreenBg), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    home_ = makeContainer(parent, 0, 0, 320, 170);
    portal_ = makeContainer(parent, 0, 0, 320, 170);

    // Left circular dial mirroring the 480px circular screen.
    face_ = makeContainer(home_, 4, 4, kDialSize, kDialSize);
    lv_obj_set_style_radius(face_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(face_, lv_color_hex(style::kInk), 0);
    lv_obj_set_style_bg_opa(face_, LV_OPA_COVER, 0);
    style::createDialImage(face_, kDialSize, dialImage_, 8);

    actualArc_ = lv_arc_create(face_);
    lv_obj_set_size(actualArc_, 128, 128);
    lv_obj_center(actualArc_);
    lv_arc_set_bg_angles(actualArc_, 135, 45);
    lv_arc_set_range(actualArc_, style::kDialMin * 10, style::kDialMax * 10);
    lv_obj_set_style_arc_opa(actualArc_, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_color(actualArc_, lv_color_hex(style::kCyan), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(actualArc_, 2, LV_PART_INDICATOR);
    lv_obj_remove_style(actualArc_, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(actualArc_, LV_OBJ_FLAG_CLICKABLE);

    auto* scale = lv_scale_create(face_);
    lv_obj_set_size(scale, 140, 140);
    lv_obj_center(scale);
    lv_scale_set_mode(scale, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_total_tick_count(scale, (style::kDialMax - style::kDialMin) + 1);
    lv_scale_set_major_tick_every(scale, 5);
    lv_scale_set_range(scale, style::kDialMin, style::kDialMax);
    lv_scale_set_angle_range(scale, 270);
    lv_scale_set_rotation(scale, 135);
    lv_scale_set_label_show(scale, false);
    lv_obj_set_style_length(scale, 3, LV_PART_ITEMS);
    lv_obj_set_style_length(scale, 7, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(scale, lv_color_hex(style::kTickMinor), LV_PART_ITEMS);
    lv_obj_set_style_line_color(scale, lv_color_hex(style::kTickMajor), LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(scale, 0, LV_PART_MAIN);
    lv_obj_remove_flag(scale, LV_OBJ_FLAG_CLICKABLE);

    setMarker_ = style::createMarkerDot(face_, 14, style::kGold, 2);
    lv_obj_set_style_shadow_width(setMarker_, 8, 0);
    lv_obj_set_style_shadow_opa(setMarker_, LV_OPA_40, 0);
    actualMarker_ = style::createMarkerDot(face_, 8, style::kCyan, 1);

    setpointCaption_ = makeLabel(face_, "CONSIGNE", 0, 42, 108, &lv_font_montserrat_12, style::kCaption, LV_TEXT_ALIGN_CENTER);
    lv_obj_align(setpointCaption_, LV_ALIGN_TOP_MID, 0, 42);
    target_ = makeLabel(face_, "19.0°", 0, 59, 114, &lv_font_montserrat_32, style::kWhite, LV_TEXT_ALIGN_CENTER);
    lv_obj_align(target_, LV_ALIGN_TOP_MID, 0, 59);

    heatingBadge_ = lv_obj_create(face_);
    lv_obj_remove_style_all(heatingBadge_);
    lv_obj_set_size(heatingBadge_, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(heatingBadge_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(heatingBadge_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(heatingBadge_, 1, 0);
    lv_obj_set_style_pad_hor(heatingBadge_, 9, 0);
    lv_obj_set_style_pad_ver(heatingBadge_, 2, 0);
    lv_obj_remove_flag(heatingBadge_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(heatingBadge_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(heatingBadge_, LV_ALIGN_TOP_MID, 0, 120);
    heating_ = lv_label_create(heatingBadge_);
    lv_label_set_text(heating_, "EN VEILLE");
    lv_obj_set_style_text_font(heating_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(heating_, lv_color_hex(style::kMuted), 0);

    // Right column: Wi-Fi status, Ambiance card, Weather card, subtle key hint.
    auto* wifiRow = makeContainer(home_, 174, 6, 140, 16);
    lv_obj_set_flex_flow(wifiRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(wifiRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(wifiRow, 6, 0);
    wifiDot_ = lv_obj_create(wifiRow);
    lv_obj_remove_style_all(wifiDot_);
    lv_obj_set_size(wifiDot_, 7, 7);
    lv_obj_set_style_radius(wifiDot_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(wifiDot_, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(wifiDot_, lv_color_hex(style::kTickMinor), 0);
    network_ = lv_label_create(wifiRow);
    lv_obj_set_width(network_, 126);
    lv_label_set_long_mode(network_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(network_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(network_, lv_color_hex(style::kMuted), 0);
    lv_label_set_text(network_, "WI-FI OFF");

    auto* ambientCard = makeCard(home_, 172, 26, 142, 62);
    makeLabel(ambientCard, "AMBIANCE", 10, 6, 122, &lv_font_montserrat_12, style::kCaption);
    ambient_ = makeLabel(ambientCard, "--.- °C", 10, 21, 122, &lv_font_montserrat_24, style::kCyan);
    humidity_ = makeLabel(ambientCard, "Humidite -- %", 10, 44, 122, &lv_font_montserrat_12, style::kMuted);

    auto* weatherCard = makeCard(home_, 172, 92, 142, 58);
    weatherIcon_ = makeContainer(weatherCard, 8, 11, 36, 36);
    lv_obj_add_event_cb(weatherIcon_, drawWeatherIcon, LV_EVENT_DRAW_MAIN, this);
    weatherTemp_ = makeLabel(weatherCard, "", 48, 6, 86, &lv_font_montserrat_16, style::kCyan);
    weatherDesc_ = makeLabel(weatherCard, "Meteo", 48, 24, 86, &lv_font_montserrat_12, style::kWeatherText);
    lv_label_set_long_mode(weatherDesc_, LV_LABEL_LONG_DOT);
    weatherDaily_ = makeLabel(weatherCard, "a configurer", 48, 39, 86, &lv_font_montserrat_12, style::kMuted);
    lv_label_set_long_mode(weatherDaily_, LV_LABEL_LONG_DOT);

    hint_ = makeLabel(home_, "- / +  |  Long : menu", 172, 154, 142, &lv_font_montserrat_12, style::kTickMinor, LV_TEXT_ALIGN_CENTER);

    // Portal / connection screen in the same dark forest palette.
    auto* portalCard = makeCard(portal_, 6, 6, 308, 158, style::kMenuBorder, 16);
    portalTitle_ = makeLabel(portalCard, "CONNEXION", 12, 10, 284, &lv_font_montserrat_16, style::kWhite, LV_TEXT_ALIGN_CENTER);
    body_ = makeLabel(portalCard, "", 14, 36, 174, &lv_font_montserrat_12, 0xaac7b7, LV_TEXT_ALIGN_LEFT);

    auto* codeCard = makeCard(portalCard, 194, 35, 100, 56, style::kRowBorder, 14);
    lv_obj_set_style_bg_color(codeCard, lv_color_hex(style::kRowBgTop), 0);
    lv_obj_set_style_bg_grad_color(codeCard, lv_color_hex(style::kRowBgBottom), 0);
    lv_obj_set_style_bg_grad_dir(codeCard, LV_GRAD_DIR_VER, 0);
    code_ = makeLabel(codeCard, "", 0, 0, 96, &lv_font_montserrat_32, style::kGold, LV_TEXT_ALIGN_CENTER);
    lv_obj_center(code_);

    portalHelp_ = makeLabel(portalCard, "", 14, 114, 280, &lv_font_montserrat_12, style::kMuted, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(portal_, LV_OBJ_FLAG_HIDDEN);
}

bool TDisplayS3Screen::rotate(int steps) {
    if (wifi_->page() == WifiSetup::Page::Portal && steps != 0) {
        wifi_->press();
        return true;
    }
    return wifi_->rotate(steps);
}

void TDisplayS3Screen::render(const State& state) {
    const bool portal = wifi_->page() != WifiSetup::Page::Home;
    if (portal) {
        lv_obj_add_flag(home_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(portal_, LV_OBJ_FLAG_HIDDEN);
        setText(portalTitle_, wifi_->title().c_str());
        setText(body_, wifi_->body().c_str());
        setText(code_, wifi_->choice().c_str());
        setText(portalHelp_, wifi_->help().c_str());
        return;
    }
    lv_obj_add_flag(portal_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(home_, LV_OBJ_FLAG_HIDDEN);

    const bool displayEnabled = state.enabled && state.mode != OperatingMode::Eco;
    char value[64];
    const uint32_t tickNow = lv_tick_get();
    if (state.setpoint != lastSetpoint_) {
        if (lastSetpoint_ > -900.0) setpointHighlightUntil_ = tickNow + 1500;
        lastSetpoint_ = state.setpoint;
        const lv_color_t color = style::temperatureColor(state.setpoint);
        lv_obj_set_style_bg_color(setMarker_, color, 0);
        lv_obj_set_style_shadow_color(setMarker_, color, 0);
        style::positionDialMarker(setMarker_, kDialSize, state.setpoint, 74);
    }
    const bool highlight = setpointHighlightUntil_ != 0 && int32_t(tickNow - setpointHighlightUntil_) < 0;
    if (!highlight) setpointHighlightUntil_ = 0;

    const int sensorOnline = (state.sensorOnline && state.measurement) ? 1 : 0;
    if (sensorOnline) {
        const double temp = state.measurement->temperature;
        const double hum = state.measurement->humidity;
        if (lastSensorOnline_ != 1) {
            lastSensorOnline_ = 1;
            lv_obj_set_style_text_font(ambient_, &lv_font_montserrat_24, 0);
            lv_obj_set_style_text_color(ambient_, lv_color_hex(style::kCyan), 0);
            lv_obj_set_pos(ambient_, 10, 21);
            lv_obj_remove_flag(actualArc_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(actualMarker_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(setMarker_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_text_color(target_, lv_color_hex(style::kWhite), 0);
            lv_obj_set_style_text_color(humidity_, lv_color_hex(style::kMuted), 0);
            setText(hint_, "- / +  |  Long : menu");
        }
        std::snprintf(value, sizeof(value), "%.1f°", state.setpoint);
        setText(target_, value);
        setText(setpointCaption_, "CONSIGNE");
        lv_obj_set_style_text_color(setpointCaption_, lv_color_hex(highlight ? style::kGold : style::kCaption), 0);
        std::snprintf(value, sizeof(value), "%.1f °C", temp);
        setText(ambient_, value);
        std::snprintf(value, sizeof(value), "Humidite %.0f %%", hum);
        setText(humidity_, value);
        if (std::abs(temp - lastAmbient_) >= 0.05) {
            lastAmbient_ = temp;
            lv_arc_set_value(actualArc_, static_cast<int>(std::lround(std::clamp(temp, double(style::kDialMin), double(style::kDialMax)) * 10.0)));
            style::positionDialMarker(actualMarker_, kDialSize, temp, 63);
        }
    } else {
        if (lastSensorOnline_ != 0) {
            lastSensorOnline_ = 0;
            lastAmbient_ = -1000.0;
            lv_obj_set_style_text_font(ambient_, &lv_font_montserrat_16, 0);
            lv_obj_set_style_text_color(ambient_, lv_color_hex(style::kWarning), 0);
            lv_obj_set_pos(ambient_, 10, 24);
            setText(ambient_, "Sonde absente");
            lv_obj_add_flag(actualArc_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(actualMarker_, LV_OBJ_FLAG_HIDDEN);
            setText(hint_, "- OFF | + ON | Menu");
        }
        const bool manualOn = state.manualHeating && displayEnabled;
        const bool manualOff = !displayEnabled;
        if (manualOn || manualOff) {
            lv_obj_add_flag(setMarker_, LV_OBJ_FLAG_HIDDEN);
            setText(setpointCaption_, "MANUEL");
            lv_obj_set_style_text_color(setpointCaption_, lv_color_hex(manualOn ? style::kGold : style::kCaption), 0);
            setText(target_, manualOn ? "ON" : "OFF");
            lv_obj_set_style_text_color(target_, lv_color_hex(manualOn ? style::kWhite : style::kMuted), 0);
        } else {
            lv_obj_remove_flag(setMarker_, LV_OBJ_FLAG_HIDDEN);
            setText(setpointCaption_, "SANS SONDE");
            lv_obj_set_style_text_color(setpointCaption_, lv_color_hex(style::kCaption), 0);
            std::snprintf(value, sizeof(value), "%.1f°", state.setpoint);
            setText(target_, value);
            lv_obj_set_style_text_color(target_, lv_color_hex(style::kWhite), 0);
        }
        const bool shellyWarn = shellyKnown_ && (!shellyConfigured_ || !shellyEnabled_ || !shellyOnline_);
        if (shellyWarn) {
            setText(humidity_, !shellyConfigured_ ? "Shelly non regle" : !shellyEnabled_ ? "Shelly non active" : "Shelly hors ligne");
            lv_obj_set_style_text_color(humidity_, lv_color_hex(style::kWarning), 0);
        } else {
            setText(humidity_, manualOn ? "Chauffe forcee" : manualOff ? "Chauffage coupe" : "Mode repli actif");
            lv_obj_set_style_text_color(humidity_, lv_color_hex(style::kMuted), 0);
        }
    }

    const int visual = !displayEnabled ? 0 : state.heatingRequested ? 1 : !state.sensorOnline ? 2 : 0;
    setText(heating_, !displayEnabled ? (state.sensorOnline ? "SUSPENDU" : "ARRET") : state.heatingRequested ? "CHAUFFAGE" : !state.sensorOnline ? "REPLI" : "EN VEILLE");
    if (visual != lastHeatingVisual_) {
        lastHeatingVisual_ = visual;
        const auto palette = style::heatingBadgeColors(visual);
        lv_obj_set_style_bg_color(heatingBadge_, lv_color_hex(palette.bg), 0);
        lv_obj_set_style_border_color(heatingBadge_, lv_color_hex(palette.border), 0);
        lv_obj_set_style_text_color(heating_, lv_color_hex(palette.fg), 0);
    }

    const std::string ssid = wifi_->connectedSsid();
    const bool connected = !ssid.empty();
    const bool connecting = wifi_->connecting();
    const int wifiVisual = connected ? 2 : connecting ? 1 : 0;
    if (wifiVisual != lastWifiVisual_) {
        lastWifiVisual_ = wifiVisual;
        lv_obj_set_style_bg_color(wifiDot_, lv_color_hex(connected ? style::kWifiConnected : connecting ? style::kGold : style::kTickMinor), 0);
    }
    setText(network_, connected ? (wifi_->simulated() ? "WI-FI DEMO" : ssid.c_str()) : connecting ? "WI-FI ..." : "WI-FI OFF");
}

void TDisplayS3Screen::renderShelly(bool configured, bool enabled, bool online) {
    shellyKnown_ = true;
    shellyConfigured_ = configured;
    shellyEnabled_ = enabled;
    shellyOnline_ = online;
}

void TDisplayS3Screen::renderWeather(const WeatherSnapshot& w) {
    const int code = w.available ? w.code : -1;
    if (weatherCode_ != code) {
        weatherCode_ = code;
        lv_obj_invalidate(weatherIcon_);
    }
    char buf[80];
    if (w.available) {
        std::snprintf(buf, sizeof(buf), "%s%.1f°", w.stale ? "~" : "", w.temperature);
        setText(weatherTemp_, buf);
        lv_obj_remove_flag(weatherTemp_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(weatherDesc_, 48, 24);
        lv_obj_set_pos(weatherDaily_, 48, 39);
        setText(weatherDesc_, weatherDescription(w.code).c_str());
        lv_obj_set_style_text_color(weatherDesc_, lv_color_hex(style::kWeatherText), 0);
        if (w.dailyAvailable) {
            std::snprintf(buf, sizeof(buf), "Min %.0f° Max %.0f°", w.minimum, w.maximum);
            setText(weatherDaily_, buf);
        } else {
            setText(weatherDaily_, w.stale ? "Donnees anciennes" : "");
        }
    } else {
        lv_obj_add_flag(weatherTemp_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(weatherDesc_, 48, 13);
        lv_obj_set_pos(weatherDaily_, 48, 29);
        setText(weatherDesc_, "Meteo");
        lv_obj_set_style_text_color(weatherDesc_, lv_color_hex(style::kMuted), 0);
        setText(weatherDaily_, w.state != "disabled" ? "indisponible" : "a configurer");
    }
}
} // namespace thermostat
