#include "ThermostatScreen.h"
#include <algorithm>
#include <cmath>
namespace thermostat {
namespace {
constexpr uint32_t gold=0xefb36e,blue=0x78d3cf,ink=0x14251c;
lv_obj_t* label(lv_obj_t* parent,const char* text,int y,const lv_font_t* font,uint32_t color,int width=0){
    auto* item=lv_label_create(parent);lv_label_set_text(item,text);
    lv_obj_set_style_text_font(item,font,0);lv_obj_set_style_text_color(item,lv_color_hex(color),0);
    lv_obj_set_style_text_align(item,LV_TEXT_ALIGN_CENTER,0);
    if(width){lv_obj_set_width(item,width);lv_label_set_long_mode(item,LV_LABEL_LONG_DOT);}
    lv_obj_align(item,LV_ALIGN_TOP_MID,0,y);return item;
}
lv_obj_t* arc(lv_obj_t* parent,int size,int width,uint32_t color){
    auto* obj=lv_arc_create(parent);lv_obj_set_size(obj,size,size);lv_obj_center(obj);
    lv_arc_set_bg_angles(obj,135,45);lv_arc_set_range(obj,70,280);
    lv_obj_set_style_arc_width(obj,width,LV_PART_MAIN);lv_obj_set_style_arc_color(obj,lv_color_hex(0x314639),LV_PART_MAIN);
    lv_obj_set_style_arc_width(obj,width,LV_PART_INDICATOR);lv_obj_set_style_arc_color(obj,lv_color_hex(color),LV_PART_INDICATOR);
    lv_obj_remove_style(obj,nullptr,LV_PART_KNOB);lv_obj_remove_flag(obj,LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
lv_obj_t* dot(lv_obj_t* parent,int size,uint32_t color){
    auto* obj=lv_obj_create(parent);lv_obj_set_size(obj,size,size);lv_obj_set_style_radius(obj,LV_RADIUS_CIRCLE,0);
    lv_obj_set_style_bg_color(obj,lv_color_hex(color),0);lv_obj_set_style_border_width(obj,0,0);
    lv_obj_remove_flag(obj,LV_OBJ_FLAG_CLICKABLE);return obj;
}
}
void ThermostatScreen::create(lv_obj_t* parent,int diameter,WifiSetup& wifi){
    wifi_=&wifi;diameter_=diameter;const bool large=diameter>=400;
    lv_obj_set_style_bg_color(parent,lv_color_hex(0x070c09),0);
    face_=lv_obj_create(parent);lv_obj_set_size(face_,diameter,diameter);lv_obj_center(face_);
    lv_obj_set_style_radius(face_,LV_RADIUS_CIRCLE,0);lv_obj_set_style_bg_color(face_,lv_color_hex(ink),0);
    lv_obj_set_style_border_width(face_,0,0);lv_obj_set_style_pad_all(face_,0,0);lv_obj_remove_flag(face_,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(face_,clicked,LV_EVENT_CLICKED,this);
    const int width=large?5:3;
    setArc_=arc(face_,diameter-14,width,gold);actualArc_=arc(face_,diameter-34,width,blue);
    auto* scale=lv_scale_create(face_);lv_obj_set_size(scale,diameter-52,diameter-52);lv_obj_center(scale);
    lv_scale_set_mode(scale,LV_SCALE_MODE_ROUND_INNER);lv_scale_set_total_tick_count(scale,43);
    lv_scale_set_major_tick_every(scale,10);lv_scale_set_range(scale,7,28);lv_scale_set_angle_range(scale,270);lv_scale_set_rotation(scale,135);lv_scale_set_label_show(scale,false);
    lv_obj_set_style_length(scale,large?8:4,LV_PART_ITEMS);lv_obj_set_style_length(scale,large?13:6,LV_PART_INDICATOR);
    lv_obj_set_style_line_color(scale,lv_color_hex(0x61705b),LV_PART_ITEMS);lv_obj_set_style_line_color(scale,lv_color_hex(0x92a17e),LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(scale,0,LV_PART_MAIN);lv_obj_remove_flag(scale,LV_OBJ_FLAG_CLICKABLE);
    setMarker_=dot(face_,large?13:9,gold);actualMarker_=dot(face_,large?11:7,blue);
    wifiLabel_=label(face_,"MANUEL / WI-FI OFF",diameter*18/100,&lv_font_montserrat_12,0xa6b49a);
    ambient_=label(face_,"Ambiance",diameter*27/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,blue);
    target_=label(face_,"19.0°",diameter*36/100,&lv_font_montserrat_48,gold);
    label(face_,"CONSIGNE",diameter*59/100,&lv_font_montserrat_12,gold);
    heating_=label(face_,"En attente",diameter*69/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0xeaf0db);
    humidity_=label(face_,"Sonde simulee",diameter*80/100,&lv_font_montserrat_12,0xa6b49a);
    label(face_,"7 - 28 °C",diameter*89/100,&lv_font_montserrat_12,0x9ba98e);
    // Menu lives above the complete dial; all gestures continue to be encoder actions.
    menu_=lv_obj_create(face_);lv_obj_set_size(menu_,diameter-6,diameter-6);lv_obj_center(menu_);
    lv_obj_set_style_radius(menu_,LV_RADIUS_CIRCLE,0);lv_obj_set_style_bg_color(menu_,lv_color_hex(ink),0);
    lv_obj_set_style_border_width(menu_,1,0);lv_obj_set_style_border_color(menu_,lv_color_hex(0x536348),0);
    lv_obj_set_style_pad_all(menu_,0,0);lv_obj_remove_flag(menu_,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(menu_,clicked,LV_EVENT_CLICKED,this);
    menuTitle_=label(menu_,"REGLAGES",diameter*15/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0xeaf0db);
    menuBody_=label(menu_,"",diameter*25/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0xc6d0bc,diameter*70/100);
    menuChoice_=label(menu_,"",diameter*50/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,gold,diameter*76/100);
    menuHelp_=label(menu_,"",diameter*70/100,&lv_font_montserrat_12,0x9dac91,diameter*73/100);
    lv_obj_set_height(menuBody_,diameter*24/100);lv_obj_set_height(menuChoice_,diameter*18/100);lv_obj_set_height(menuHelp_,diameter*23/100);
    for(auto* item:{menuTitle_,menuBody_,menuChoice_,menuHelp_})lv_obj_add_flag(item,LV_OBJ_FLAG_EVENT_BUBBLE);
    for(int i=0;i<13;i++){
        wheel_[i]=label(menu_,"",0,large?&lv_font_montserrat_20:&lv_font_montserrat_12,i==6?0x14251c:0x98b394);
        lv_obj_set_size(wheel_[i],large?42:28,large?32:22);
        lv_obj_set_style_radius(wheel_[i],8,0);lv_obj_set_style_pad_top(wheel_[i],large?4:3,0);
        if(i==6){lv_obj_set_style_bg_color(wheel_[i],lv_color_hex(gold),0);lv_obj_set_style_bg_opa(wheel_[i],LV_OPA_COVER,0);}
        lv_obj_add_flag(wheel_[i],LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(wheel_[i],LV_OBJ_FLAG_EVENT_BUBBLE);
    }
    lv_obj_add_flag(menu_,LV_OBJ_FLAG_HIDDEN);
}
void ThermostatScreen::clicked(lv_event_t* event){static_cast<ThermostatScreen*>(lv_event_get_user_data(event))->press();}
void ThermostatScreen::press(){wifi_->press();renderMenu();}
bool ThermostatScreen::rotate(int steps){bool consumed=wifi_->rotate(steps);if(consumed)renderMenu();return consumed;}
void ThermostatScreen::renderMenu(){
    if(wifi_->page()==WifiSetup::Page::Home){lv_obj_add_flag(menu_,LV_OBJ_FLAG_HIDDEN);return;}
    lv_obj_remove_flag(menu_,LV_OBJ_FLAG_HIDDEN);
    const bool password=wifi_->page()==WifiSetup::Page::Password;
    for(int i=0;i<13;i++){
        if(!password){lv_obj_add_flag(wheel_[i],LV_OBJ_FLAG_HIDDEN);continue;}
        lv_obj_remove_flag(wheel_[i],LV_OBJ_FLAG_HIDDEN);lv_label_set_text(wheel_[i],wifi_->wheelToken(i-6).c_str());
        const double angle=(270+(i-6)*24)*3.141592653589793/180;
        const int radius=diameter_/2-(diameter_>=400?24:16);
        lv_obj_set_align(wheel_[i],LV_ALIGN_TOP_LEFT);
        lv_obj_set_pos(wheel_[i],diameter_/2+static_cast<int>(radius*std::cos(angle))-lv_obj_get_width(wheel_[i])/2,
                                  diameter_/2+static_cast<int>(radius*std::sin(angle))-lv_obj_get_height(wheel_[i])/2);
    }
    lv_obj_set_width(menuBody_,diameter_*(password?62:70)/100);
    lv_obj_set_height(menuBody_,diameter_*(password?30:24)/100);
    lv_obj_align(menuBody_,LV_ALIGN_TOP_MID,0,diameter_*(password?37:25)/100);
    lv_obj_align(menuTitle_,LV_ALIGN_TOP_MID,0,diameter_*(password?22:15)/100);
    lv_obj_align(menuChoice_,LV_ALIGN_TOP_MID,0,diameter_*(password?70:50)/100);
    lv_obj_align(menuHelp_,LV_ALIGN_TOP_MID,0,diameter_*(password?79:70)/100);
    lv_obj_set_style_text_font(menuBody_,password?&lv_font_montserrat_12:(diameter_>=400?&lv_font_montserrat_20:&lv_font_montserrat_12),0);
    lv_label_set_text(menuTitle_,wifi_->title().c_str());lv_label_set_text(menuBody_,wifi_->body().c_str());
    lv_label_set_text(menuChoice_,wifi_->choice().c_str());lv_label_set_text(menuHelp_,wifi_->help().c_str());
}
void ThermostatScreen::marker(lv_obj_t* obj,double temperature,int radius){
    double fraction=(std::clamp(temperature,kMinSetpoint,kMaxSetpoint)-kMinSetpoint)/(kMaxSetpoint-kMinSetpoint);
    const double angle=(135+270*fraction)*3.141592653589793/180;
    lv_obj_set_pos(obj,diameter_/2+static_cast<int>(std::round(radius*std::cos(angle)))-lv_obj_get_width(obj)/2,
                       diameter_/2+static_cast<int>(std::round(radius*std::sin(angle)))-lv_obj_get_height(obj)/2);
}
void ThermostatScreen::render(const State& s){
    lv_label_set_text_fmt(target_,"%.1f°",s.setpoint);lv_arc_set_value(setArc_,static_cast<int>(std::lround(s.setpoint*10)));
    marker(setMarker_,s.setpoint,(diameter_-14)/2-(diameter_>=400?2:1));
    if(s.sensorOnline && s.measurement){
        lv_label_set_text_fmt(ambient_,"Ambiance  %.1f °C",s.measurement->temperature);lv_label_set_text_fmt(humidity_,"Humidite  %.0f %%",s.measurement->humidity);
        lv_obj_remove_flag(actualArc_,LV_OBJ_FLAG_HIDDEN);lv_obj_remove_flag(actualMarker_,LV_OBJ_FLAG_HIDDEN);
        lv_arc_set_value(actualArc_,static_cast<int>(std::lround(std::clamp(s.measurement->temperature,kMinSetpoint,kMaxSetpoint)*10)));
        marker(actualMarker_,s.measurement->temperature,(diameter_-34)/2-(diameter_>=400?2:1));
    }else{
        lv_label_set_text(ambient_,"Sonde indisponible");lv_label_set_text(humidity_,"Repli Confort");
        lv_obj_add_flag(actualArc_,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(actualMarker_,LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text(heating_,!s.sensorOnline?"Thermostat radiateur":s.heatingRequested?"Chauffage demande":"En attente");
    lv_label_set_text(wifiLabel_,!wifi_->connectedSsid().empty()?(wifi_->simulated()?"MANUEL / WI-FI DEMO":"MANUEL / WI-FI OK"):"MANUEL / WI-FI OFF");
    renderMenu();
}
}
