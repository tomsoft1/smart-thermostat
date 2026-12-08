#include "ui/TDisplayS3Screen.h"
#include <cstdio>
#include <cstring>
namespace thermostat {
namespace {
lv_obj_t* text(lv_obj_t* p,int x,int y,int w,const lv_font_t* font,uint32_t color){
 auto* o=lv_label_create(p);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(color),0);lv_label_set_text(o,"");return o;
}
void set(lv_obj_t* label,const char* value){if(std::strcmp(lv_label_get_text(label),value))lv_label_set_text(label,value);}
lv_obj_t* panel(lv_obj_t* parent){auto* o=lv_obj_create(parent);lv_obj_remove_style_all(o);lv_obj_set_size(o,320,170);lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;}
}
void TDisplayS3Screen::create(lv_obj_t* parent,int,WifiSetup& wifi){
 wifi_=&wifi;lv_obj_set_style_bg_color(parent,lv_color_hex(0xf7fbff),0);lv_obj_remove_flag(parent,LV_OBJ_FLAG_SCROLLABLE);
 home_=panel(parent);portal_=panel(parent);
 lv_label_set_text(text(home_,12,5,130,&lv_font_montserrat_12,0x1265ab),"THERMOSTAT");
 network_=text(home_,155,5,154,&lv_font_montserrat_12,0x58687b);lv_label_set_long_mode(network_,LV_LABEL_LONG_DOT);
 lv_label_set_text(text(home_,12,30,140,&lv_font_montserrat_12,0x58687b),"AMBIANCE");
 ambient_=text(home_,12,48,150,&lv_font_montserrat_32,0x172b44);
 humidity_=text(home_,14,91,145,&lv_font_montserrat_16,0x58687b);
 target_=text(home_,163,38,155,&lv_font_montserrat_48,0x1265ab);
 status_=text(home_,165,99,150,&lv_font_montserrat_12,0x58687b);
 weather_=text(home_,12,124,300,&lv_font_montserrat_12,0x172b44);
 lv_label_set_text(text(home_,12,153,305,&lv_font_montserrat_12,0x58687b),"- / +    Appui long : connexion");
 lv_label_set_text(text(portal_,12,5,300,&lv_font_montserrat_16,0x1265ab),"CONNEXION NAVIGATEUR");
 body_=text(portal_,12,28,300,&lv_font_montserrat_12,0x172b44);
 code_=text(portal_,12,80,296,&lv_font_montserrat_48,0x1265ab);lv_obj_set_style_text_align(code_,LV_TEXT_ALIGN_CENTER,0);
 lv_label_set_text(text(portal_,12,151,300,&lv_font_montserrat_12,0x58687b),"Appui court : retour au thermostat");
}
void TDisplayS3Screen::render(const State& state){
 const bool portal=wifi_->page()!=WifiSetup::Page::Home;
 if(portal){lv_obj_add_flag(home_,LV_OBJ_FLAG_HIDDEN);lv_obj_remove_flag(portal_,LV_OBJ_FLAG_HIDDEN);set(body_,wifi_->body().c_str());set(code_,wifi_->choice().c_str());return;}
 lv_obj_add_flag(portal_,LV_OBJ_FLAG_HIDDEN);lv_obj_remove_flag(home_,LV_OBJ_FLAG_HIDDEN);
 char value[64];std::snprintf(value,sizeof(value),"%.1f°",state.setpoint);set(target_,value);
 if(state.sensorOnline&&state.measurement){std::snprintf(value,sizeof(value),"%.1f°",state.measurement->temperature);set(ambient_,value);std::snprintf(value,sizeof(value),"Humidité %.0f %%",state.measurement->humidity);set(humidity_,value);}
 else{set(ambient_,"--.-°");set(humidity_,"Sonde absente");}
 set(status_,!state.enabled?"SUSPENDU":!state.sensorOnline?"REPLI":state.heatingRequested?"CHAUFFAGE":"VEILLE");
 set(network_,wifi_->connectedSsid().empty()?"Wi-Fi non connecté":wifi_->connectedSsid().c_str());
}
void TDisplayS3Screen::renderWeather(const WeatherSnapshot& w){
 char value[160];
 if(w.available&&w.dailyAvailable)std::snprintf(value,sizeof(value),"Dehors %.0f° · %s\nMin %.0f° / max %.0f°%s",w.temperature,weatherDescription(w.code).c_str(),w.minimum,w.maximum,w.stale?" · ancien":"");
 else if(w.available)std::snprintf(value,sizeof(value),"Dehors %.0f° · %s",w.temperature,weatherDescription(w.code).c_str());
 else std::snprintf(value,sizeof(value),"%s",w.state!="disabled"?"Météo indisponible":"Météo à configurer");
 set(weather_,value);
}
}
