#include "ThermostatScreen.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#ifdef THERMOSTAT_ELECROW_21
#include <esp_heap_caps.h>
#endif
namespace thermostat {
namespace {
constexpr int dialMin=-5,dialMax=40;
constexpr uint32_t ink=0x10231f,white=0xf2f9ed,cyan=0x79e6e3,gold=0xffd18c;
void text(lv_obj_t* label,const std::string& value){
    if(value!=lv_label_get_text(label))lv_label_set_text(label,value.c_str());
}
lv_obj_t* label(lv_obj_t* parent,const char* value,int y,const lv_font_t* font,uint32_t color,int width=0){
    auto* item=lv_label_create(parent);lv_label_set_text(item,value);
    lv_obj_set_style_text_font(item,font,0);lv_obj_set_style_text_color(item,lv_color_hex(color),0);
    lv_obj_set_style_text_align(item,LV_TEXT_ALIGN_CENTER,0);
    if(width){lv_obj_set_width(item,width);lv_label_set_long_mode(item,LV_LABEL_LONG_DOT);}
    lv_obj_align(item,LV_ALIGN_TOP_MID,0,y);return item;
}
lv_color_t temperatureColor(double temperature){
    struct Stop {double at;uint32_t color;};
    constexpr Stop stops[]={{dialMin,0x409bff},{10,0x3bd7d1},{17.5,0xb7e575},{25,0xffc566},{dialMax,0xff595e}};
    temperature=std::clamp(temperature,double(dialMin),double(dialMax));
    for(size_t i=1;i<sizeof(stops)/sizeof(stops[0]);i++)if(temperature<=stops[i].at){
        double f=(temperature-stops[i-1].at)/(stops[i].at-stops[i-1].at);
        uint32_t color=0;
        for(int shift:{16,8,0}){
            int a=(stops[i-1].color>>shift)&255,b=(stops[i].color>>shift)&255;
            color|=static_cast<uint32_t>(std::lround(a+(b-a)*f))<<shift;
        }
        return lv_color_hex(color);
    }
    return lv_color_hex(stops[4].color);
}
lv_obj_t* dot(lv_obj_t* parent,int size,uint32_t color){
    auto* item=lv_obj_create(parent);lv_obj_set_size(item,size,size);
    lv_obj_set_style_radius(item,LV_RADIUS_CIRCLE,0);lv_obj_set_style_bg_color(item,lv_color_hex(color),0);
    lv_obj_set_style_border_width(item,2,0);lv_obj_set_style_border_color(item,lv_color_hex(white),0);
    lv_obj_remove_flag(item,LV_OBJ_FLAG_CLICKABLE);lv_obj_remove_flag(item,LV_OBJ_FLAG_SCROLLABLE);return item;
}
}
void ThermostatScreen::createDial(){
    // Rasterize the static dial once. Repainting it then needs one bitmap copy,
    // rather than 90 arc draw tasks for every partial framebuffer strip.
    const int d=diameter_;const size_t bytes=d*d*sizeof(uint16_t);
#ifdef THERMOSTAT_ELECROW_21
    auto* pixels=static_cast<uint16_t*>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#else
    auto* pixels=static_cast<uint16_t*>(std::malloc(bytes));
#endif
    if(!pixels)return;
    constexpr double pi=3.141592653589793;
    const double center=(d-1)*.5,outer=(d*96/100)*.5,width=std::max(10,d*4/100);
    const double middle=outer-width*.5,half=width*.5;
    const double start=135*pi/180,end=405*pi/180;
    for(int y=0;y<d;y++)for(int x=0;x<d;x++){
        double dx=x-center,dy=y-center,r=std::sqrt(dx*dx+dy*dy);
        lv_color_t base=lv_color_hex(r<d*.5?ink:0x071410),color=base;
        if(r>=outer-width-1&&r<=outer+1){
            double angle=std::atan2(dy,dx)*180/pi;if(angle<135)angle+=360;
            double distance=std::abs(r-middle),temperature=dialMin+(angle-135)*(dialMax-dialMin)/270;
            if(angle>405){
                double ds=std::hypot(dx-middle*std::cos(start),dy-middle*std::sin(start));
                double de=std::hypot(dx-middle*std::cos(end),dy-middle*std::sin(end));
                distance=std::min(ds,de);temperature=ds<de?dialMin:dialMax;
            }
            double coverage=std::clamp(half+.5-distance,0.0,1.0);
            if(coverage>0){
                auto hue=temperatureColor(temperature);
                color.red=static_cast<uint8_t>(base.red+(hue.red-base.red)*coverage);
                color.green=static_cast<uint8_t>(base.green+(hue.green-base.green)*coverage);
                color.blue=static_cast<uint8_t>(base.blue+(hue.blue-base.blue)*coverage);
            }
        }
        pixels[y*d+x]=lv_color_to_u16(color);
    }
    dialImage_.header.magic=LV_IMAGE_HEADER_MAGIC;dialImage_.header.cf=LV_COLOR_FORMAT_RGB565;
    dialImage_.header.w=d;dialImage_.header.h=d;dialImage_.header.stride=d*2;
    dialImage_.data_size=bytes;dialImage_.data=reinterpret_cast<const uint8_t*>(pixels);
    auto* dial=lv_image_create(face_);lv_image_set_src(dial,&dialImage_);lv_obj_center(dial);
    lv_obj_remove_flag(dial,LV_OBJ_FLAG_CLICKABLE);
    // The image and its descriptor live for the lifetime of the screen.
    lv_obj_add_event_cb(dial,[](lv_event_t* e){std::free(lv_event_get_user_data(e));},LV_EVENT_DELETE,pixels);
}
void ThermostatScreen::create(lv_obj_t* parent,int diameter,WifiSetup& wifi){
    wifi_=&wifi;diameter_=diameter;bool large=diameter>=400;
    lv_obj_set_style_bg_color(parent,lv_color_hex(0x071410),0);
    face_=lv_obj_create(parent);lv_obj_set_size(face_,diameter,diameter);lv_obj_center(face_);
    lv_obj_set_style_radius(face_,LV_RADIUS_CIRCLE,0);lv_obj_set_style_bg_color(face_,lv_color_hex(ink),0);
    lv_obj_set_style_border_width(face_,0,0);lv_obj_set_style_pad_all(face_,0,0);
    lv_obj_remove_flag(face_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_event_cb(face_,clicked,LV_EVENT_CLICKED,this);
    createDial();
    actualArc_=lv_arc_create(face_);lv_obj_set_size(actualArc_,diameter*83/100,diameter*83/100);lv_obj_center(actualArc_);
    lv_arc_set_bg_angles(actualArc_,135,45);lv_arc_set_range(actualArc_,dialMin*10,dialMax*10);
    lv_obj_set_style_arc_opa(actualArc_,LV_OPA_TRANSP,LV_PART_MAIN);
    lv_obj_set_style_arc_color(actualArc_,lv_color_hex(cyan),LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(actualArc_,large?3:2,LV_PART_INDICATOR);
    lv_obj_remove_style(actualArc_,nullptr,LV_PART_KNOB);lv_obj_remove_flag(actualArc_,LV_OBJ_FLAG_CLICKABLE);
    auto* scale=lv_scale_create(face_);lv_obj_set_size(scale,diameter*88/100,diameter*88/100);lv_obj_center(scale);
    lv_scale_set_mode(scale,LV_SCALE_MODE_ROUND_INNER);lv_scale_set_total_tick_count(scale,(dialMax-dialMin)*2+1);lv_scale_set_major_tick_every(scale,10);
    lv_scale_set_range(scale,dialMin,dialMax);lv_scale_set_angle_range(scale,270);lv_scale_set_rotation(scale,135);lv_scale_set_label_show(scale,true);
    static const char* degrees[]={"-5°","0°","5°","10°","15°","20°","25°","30°","35°","40°",nullptr};lv_scale_set_text_src(scale,degrees);
    lv_obj_set_style_length(scale,large?8:4,LV_PART_ITEMS);lv_obj_set_style_length(scale,large?17:8,LV_PART_INDICATOR);
    lv_obj_set_style_line_color(scale,lv_color_hex(0x557c70),LV_PART_ITEMS);lv_obj_set_style_line_color(scale,lv_color_hex(0xb7d2c2),LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale,2,LV_PART_INDICATOR);lv_obj_set_style_arc_width(scale,0,LV_PART_MAIN);
    lv_obj_set_style_text_color(scale,lv_color_hex(0xc9ded0),LV_PART_INDICATOR);
    lv_obj_set_style_text_font(scale,large?&lv_font_montserrat_20:&lv_font_montserrat_12,LV_PART_INDICATOR);
    lv_obj_remove_flag(scale,LV_OBJ_FLAG_CLICKABLE);
    setMarker_=dot(face_,large?26:16,gold);actualMarker_=dot(face_,large?12:8,cyan);
    lv_obj_set_style_shadow_width(setMarker_,large?14:7,0);lv_obj_set_style_shadow_opa(setMarker_,LV_OPA_40,0);

    wifiRow_=lv_obj_create(face_);lv_obj_remove_style_all(wifiRow_);
    lv_obj_set_size(wifiRow_,LV_SIZE_CONTENT,LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(wifiRow_,LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(wifiRow_,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(wifiRow_,large?8:4,0);
    lv_obj_remove_flag(wifiRow_,LV_OBJ_FLAG_CLICKABLE);lv_obj_remove_flag(wifiRow_,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(wifiRow_,LV_ALIGN_TOP_MID,0,diameter*185/1000);
    wifiDot_=lv_obj_create(wifiRow_);lv_obj_remove_style_all(wifiDot_);
    lv_obj_set_size(wifiDot_,large?10:5,large?10:5);lv_obj_set_style_radius(wifiDot_,LV_RADIUS_CIRCLE,0);
    lv_obj_set_style_bg_opa(wifiDot_,LV_OPA_COVER,0);lv_obj_set_style_bg_color(wifiDot_,lv_color_hex(0x557c70),0);
    lv_obj_remove_flag(wifiDot_,LV_OBJ_FLAG_CLICKABLE);
    wifiLabel_=lv_label_create(wifiRow_);lv_label_set_text(wifiLabel_,"WI-FI OFF");
    lv_obj_set_style_text_font(wifiLabel_,large?&lv_font_montserrat_16:&lv_font_montserrat_12,0);
    lv_obj_set_style_text_color(wifiLabel_,lv_color_hex(0x9bbbaa),0);

    ambient_=label(face_,"Sonde indisponible",diameter*24/100,large?&lv_font_montserrat_24:&lv_font_montserrat_12,cyan,diameter*60/100);
    setpointCaption_=label(face_,"CONSIGNE",diameter*39/100,&lv_font_montserrat_12,0x8ab5a2);
    target_=label(face_,"19.0°",diameter*43/100,large?&lv_font_montserrat_48:&lv_font_montserrat_32,white,diameter*60/100);
    lv_obj_set_style_transform_pivot_x(target_,diameter*30/100,0);lv_obj_set_style_transform_pivot_y(target_,0,0);
    lv_obj_set_style_transform_scale_x(target_,384,0);lv_obj_set_style_transform_scale_y(target_,384,0);

    heatingBadge_=lv_obj_create(face_);lv_obj_remove_style_all(heatingBadge_);
    lv_obj_set_size(heatingBadge_,LV_SIZE_CONTENT,LV_SIZE_CONTENT);
    lv_obj_set_style_radius(heatingBadge_,LV_RADIUS_CIRCLE,0);
    lv_obj_set_style_bg_opa(heatingBadge_,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(heatingBadge_,1,0);
    lv_obj_set_style_pad_hor(heatingBadge_,large?18:10,0);
    lv_obj_set_style_pad_ver(heatingBadge_,large?6:3,0);
    lv_obj_remove_flag(heatingBadge_,LV_OBJ_FLAG_CLICKABLE);lv_obj_remove_flag(heatingBadge_,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(heatingBadge_,LV_ALIGN_TOP_MID,0,diameter*81/100);
    heating_=lv_label_create(heatingBadge_);lv_label_set_text(heating_,"EN VEILLE");
    lv_obj_set_style_text_font(heating_,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0);
    lv_obj_set_style_text_color(heating_,lv_color_hex(0x9bbbaa),0);

    weatherPanel_=lv_obj_create(face_);lv_obj_remove_style_all(weatherPanel_);
    lv_obj_set_size(weatherPanel_,diameter*64/100,diameter*14/100);lv_obj_align(weatherPanel_,LV_ALIGN_TOP_MID,0,diameter*59/100);
    lv_obj_remove_flag(weatherPanel_,LV_OBJ_FLAG_CLICKABLE);lv_obj_remove_flag(weatherPanel_,LV_OBJ_FLAG_SCROLLABLE);
    weatherIcon_=lv_obj_create(weatherPanel_);lv_obj_remove_style_all(weatherIcon_);lv_obj_set_size(weatherIcon_,diameter*11/100,diameter*11/100);
    lv_obj_set_pos(weatherIcon_,0,0);lv_obj_remove_flag(weatherIcon_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(weatherIcon_,drawWeatherIcon,LV_EVENT_DRAW_MAIN,this);
    weatherSummary_=label(weatherPanel_,"",0,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0xe2eee7,diameter*49/100);
    weatherDaily_=label(weatherPanel_,"",0,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0x9bbbaa,diameter*49/100);
    for(auto* item:{weatherSummary_,weatherDaily_}){lv_obj_set_style_text_align(item,LV_TEXT_ALIGN_LEFT,0);lv_obj_set_align(item,LV_ALIGN_TOP_LEFT);}
    lv_obj_set_pos(weatherSummary_,diameter*14/100,0);lv_obj_set_pos(weatherDaily_,diameter*14/100,diameter*6/100);
    lv_obj_add_flag(weatherPanel_,LV_OBJ_FLAG_HIDDEN);
    menu_=lv_obj_create(face_);lv_obj_set_size(menu_,diameter-6,diameter-6);lv_obj_center(menu_);
    lv_obj_set_style_radius(menu_,LV_RADIUS_CIRCLE,0);lv_obj_set_style_bg_color(menu_,lv_color_hex(ink),0);
    lv_obj_set_style_border_width(menu_,1,0);lv_obj_set_style_border_color(menu_,lv_color_hex(0x436a58),0);
    lv_obj_set_style_pad_all(menu_,0,0);lv_obj_remove_flag(menu_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_event_cb(menu_,clicked,LV_EVENT_CLICKED,this);
    selectedRow_=lv_obj_create(menu_);lv_obj_set_size(selectedRow_,diameter*82/100,diameter*16/100);
    lv_obj_align(selectedRow_,LV_ALIGN_TOP_MID,0,diameter*45/100);lv_obj_set_style_radius(selectedRow_,large?18:12,0);
    lv_obj_set_style_bg_color(selectedRow_,lv_color_hex(0x264f3e),0);lv_obj_set_style_bg_grad_color(selectedRow_,lv_color_hex(0x193b30),0);
    lv_obj_set_style_bg_grad_dir(selectedRow_,LV_GRAD_DIR_VER,0);lv_obj_set_style_border_color(selectedRow_,lv_color_hex(0x548566),0);lv_obj_set_style_border_width(selectedRow_,1,0);
    lv_obj_remove_flag(selectedRow_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(selectedRow_,LV_OBJ_FLAG_EVENT_BUBBLE);
    menuTitle_=label(menu_,"REGLAGES",diameter*16/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,white);
    menuBody_=label(menu_,"",diameter*26/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0xaac7b7,diameter*76/100);
    menuPrevious_=label(menu_,"",diameter*36/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0x739787,diameter*70/100);
    menuChoice_=label(menu_,"",diameter*49/100,large?&lv_font_montserrat_32:&lv_font_montserrat_20,gold,diameter*76/100);
    menuNext_=label(menu_,"",diameter*66/100,large?&lv_font_montserrat_20:&lv_font_montserrat_12,0x739787,diameter*70/100);
    menuHelp_=label(menu_,"",diameter*79/100,&lv_font_montserrat_12,0x9bbbaa,diameter*73/100);
    for(auto* item:{menuTitle_,menuBody_,menuPrevious_,menuChoice_,menuNext_,menuHelp_})lv_obj_add_flag(item,LV_OBJ_FLAG_EVENT_BUBBLE);
    createKeyboard();
    lv_obj_add_flag(menu_,LV_OBJ_FLAG_HIDDEN);
}
void ThermostatScreen::createKeyboard(){
    const bool large=diameter_>=400;
    passwordInput_=lv_textarea_create(menu_);
    lv_obj_set_size(passwordInput_,diameter_*76/100,diameter_*13/100);
    lv_obj_align(passwordInput_,LV_ALIGN_TOP_MID,0,diameter_*30/100);
    lv_textarea_set_one_line(passwordInput_,true);lv_textarea_set_password_mode(passwordInput_,false);
    lv_textarea_set_max_length(passwordInput_,63);lv_textarea_set_placeholder_text(passwordInput_,"Mot de passe");
    lv_obj_set_style_text_font(passwordInput_,large?&lv_font_montserrat_32:&lv_font_montserrat_20,0);
    lv_obj_set_style_text_color(passwordInput_,lv_color_hex(white),0);
    lv_obj_set_style_bg_color(passwordInput_,lv_color_hex(0x193b30),0);
    lv_obj_set_style_border_color(passwordInput_,lv_color_hex(0x548566),0);
    lv_obj_set_style_pad_all(passwordInput_,large?10:4,0);
    lv_obj_set_style_anim_duration(passwordInput_,0,0);
    lv_obj_add_event_cb(passwordInput_,passwordChanged,LV_EVENT_VALUE_CHANGED,this);
    keyboard_=lv_buttonmatrix_create(menu_);
    lv_obj_set_size(keyboard_,diameter_*77/100,diameter_*37/100);
    lv_obj_align(keyboard_,LV_ALIGN_TOP_MID,0,diameter_*44/100);
    lv_obj_set_style_bg_opa(keyboard_,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(keyboard_,0,0);
    lv_obj_set_style_pad_all(keyboard_,0,0);lv_obj_set_style_pad_row(keyboard_,large?5:3,0);lv_obj_set_style_pad_column(keyboard_,large?3:2,0);
    lv_obj_set_style_text_font(keyboard_,large?&lv_font_montserrat_20:&lv_font_montserrat_12,LV_PART_ITEMS);
    lv_obj_set_style_bg_color(keyboard_,lv_color_hex(0x264f3e),LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard_,lv_color_hex(white),LV_PART_ITEMS);
    lv_obj_set_style_border_width(keyboard_,0,LV_PART_ITEMS);lv_obj_set_style_radius(keyboard_,large?7:4,LV_PART_ITEMS);
    lv_obj_set_style_bg_color(keyboard_,lv_color_hex(0x548566),static_cast<lv_style_selector_t>(LV_PART_ITEMS)|LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(keyboard_,0,LV_PART_ITEMS);
    lv_obj_add_flag(keyboard_,LV_OBJ_FLAG_PRESS_LOCK);lv_obj_remove_flag(keyboard_,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(keyboard_,keyboardTouch,LV_EVENT_ALL,this);
    keyPreview_=label(menu_,"",0,large?&lv_font_montserrat_32:&lv_font_montserrat_20,ink);
    lv_obj_set_size(keyPreview_,diameter_*18/100,diameter_*13/100);
    lv_obj_set_style_bg_color(keyPreview_,lv_color_hex(gold),0);lv_obj_set_style_bg_opa(keyPreview_,LV_OPA_COVER,0);
    lv_obj_set_style_radius(keyPreview_,large?12:6,0);lv_obj_set_style_pad_top(keyPreview_,large?10:4,0);
    lv_obj_remove_flag(keyPreview_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(keyPreview_,LV_OBJ_FLAG_HIDDEN);
    setKeyboardMode(0);
    lv_obj_add_flag(passwordInput_,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(keyboard_,LV_OBJ_FLAG_HIDDEN);
}
void ThermostatScreen::setKeyboardMode(int mode){
    static const char* lower[]={"a","z","e","r","t","y","u","i","o","p","\n","q","s","d","f","g","h","j","k","l","m","\n","ABC","w","x","c","v","b","n",LV_SYMBOL_BACKSPACE,"\n","123",LV_SYMBOL_LEFT," ",LV_SYMBOL_RIGHT,"OK",LV_SYMBOL_CLOSE,""};
    static const char* upper[]={"A","Z","E","R","T","Y","U","I","O","P","\n","Q","S","D","F","G","H","J","K","L","M","\n","abc","W","X","C","V","B","N",LV_SYMBOL_BACKSPACE,"\n","123",LV_SYMBOL_LEFT," ",LV_SYMBOL_RIGHT,"OK",LV_SYMBOL_CLOSE,""};
    static const char* symbols[]={"1","2","3","4","5","6","7","8","9","0","\n","!","@","#","$","%","^","&","*","(",")","\n","-","_","+","=","[","]","{","}","/","\\","\n","abc","2/2"," ",LV_SYMBOL_BACKSPACE,"OK",LV_SYMBOL_CLOSE,""};
    static const char* more[]={"1","2","3","4","5","6","7","8","9","0","\n","`","~",";",":","'","\"",",",".","<",">","\n","|","?","!","@","#","$","%","&","*","-","\n","abc","1/2"," ",LV_SYMBOL_BACKSPACE,"OK",LV_SYMBOL_CLOSE,""};
    keyboardMode_=mode;lv_buttonmatrix_set_map(keyboard_,mode==0?lower:mode==1?upper:mode==2?symbols:more);
    lv_buttonmatrix_set_button_ctrl_all(keyboard_,LV_BUTTONMATRIX_CTRL_CLICK_TRIG|LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    // Give the space bar more room in the bottom row.
    lv_buttonmatrix_set_button_width(keyboard_,mode<2?30:32,3);
}
void ThermostatScreen::passwordChanged(lv_event_t* event){
    auto* self=static_cast<ThermostatScreen*>(lv_event_get_user_data(event));
    self->wifi_->editPassword(lv_textarea_get_text(self->passwordInput_));
}
uint32_t ThermostatScreen::keyAt(lv_point_t point) const{
    lv_area_t bounds;lv_obj_get_coords(keyboard_,&bounds);
    if(point.x<bounds.x1||point.x>bounds.x2||point.y<bounds.y1||point.y>bounds.y2)return LV_BUTTONMATRIX_BUTTON_NONE;
    // Use the pinned LVGL 9.1 matrix's actual layout, including variable widths.
    const auto* matrix=reinterpret_cast<const lv_buttonmatrix_t*>(keyboard_);
    uint32_t closest=LV_BUTTONMATRIX_BUTTON_NONE;int32_t best=INT32_MAX;
    for(uint32_t i=0;i<matrix->btn_cnt;i++){
        const auto& area=matrix->button_areas[i];
        int dx=point.x-bounds.x1-std::clamp(point.x-bounds.x1,area.x1,area.x2);
        int dy=point.y-bounds.y1-std::clamp(point.y-bounds.y1,area.y1,area.y2);
        int distance=dx*dx+dy*dy;if(distance<best){best=distance;closest=i;}
    }
    return closest;
}
void ThermostatScreen::previewKey(uint32_t id){
    if(id==previewId_)return;previewId_=id;
    lv_buttonmatrix_set_selected_button(keyboard_,id);
    if(id==LV_BUTTONMATRIX_BUTTON_NONE){lv_obj_add_flag(keyPreview_,LV_OBJ_FLAG_HIDDEN);return;}
    const char* key=lv_buttonmatrix_get_button_text(keyboard_,id);
    text(keyPreview_,!std::strcmp(key," ")?"SP":key);
    const auto& area=reinterpret_cast<const lv_buttonmatrix_t*>(keyboard_)->button_areas[id];
    lv_area_t bounds,parent;lv_obj_get_coords(keyboard_,&bounds);lv_obj_get_coords(menu_,&parent);
    int width=diameter_*18/100,height=diameter_*13/100;
    int x=bounds.x1-parent.x1+(area.x1+area.x2)/2-width/2;
    int y=bounds.y1-parent.y1+area.y1-height-4;
    lv_obj_set_align(keyPreview_,LV_ALIGN_TOP_LEFT);lv_obj_set_pos(keyPreview_,x,y);
    lv_obj_remove_flag(keyPreview_,LV_OBJ_FLAG_HIDDEN);
}
void ThermostatScreen::keyboardTouch(lv_event_t* event){
    const auto code=lv_event_get_code(event);
    if(code!=LV_EVENT_PRESSED&&code!=LV_EVENT_PRESSING&&code!=LV_EVENT_RELEASED&&code!=LV_EVENT_PRESS_LOST)return;
    auto* self=static_cast<ThermostatScreen*>(lv_event_get_user_data(event));
    if(code==LV_EVENT_PRESS_LOST){self->keyboardPressed_=false;self->previewKey(LV_BUTTONMATRIX_BUTTON_NONE);return;}
    auto* input=lv_event_get_indev(event);if(!input||lv_indev_get_type(input)!=LV_INDEV_TYPE_POINTER)return;
    lv_point_t point;lv_indev_get_point(input,&point);
    if(code==LV_EVENT_PRESSED)self->keyboardPressed_=true;
    if(!self->keyboardPressed_)return;
    uint32_t id=self->keyAt(point);
    if(code==LV_EVENT_RELEASED){
        self->keyboardPressed_=false;self->previewKey(LV_BUTTONMATRIX_BUTTON_NONE);
        if(id!=LV_BUTTONMATRIX_BUTTON_NONE)self->activateKey(id);
    }else{
        // LVGL normally cancels a matrix key on sliding; keep the key under
        // the finger selected, without entering text until the release.
        lv_buttonmatrix_set_selected_button(self->keyboard_,id);self->previewKey(id);
    }
}
void ThermostatScreen::activateKey(uint32_t id){
    auto* self=this;
    const char* key=lv_buttonmatrix_get_button_text(keyboard_,id);if(!key)return;
    if(!std::strcmp(key,"ABC"))self->setKeyboardMode(1);
    else if(!std::strcmp(key,"abc"))self->setKeyboardMode(0);
    else if(!std::strcmp(key,"123")||!std::strcmp(key,"1/2"))self->setKeyboardMode(2);
    else if(!std::strcmp(key,"2/2"))self->setKeyboardMode(3);
    else if(!std::strcmp(key,LV_SYMBOL_BACKSPACE))lv_textarea_delete_char(self->passwordInput_);
    else if(!std::strcmp(key,LV_SYMBOL_LEFT))lv_textarea_cursor_left(self->passwordInput_);
    else if(!std::strcmp(key,LV_SYMBOL_RIGHT))lv_textarea_cursor_right(self->passwordInput_);
    else if(!std::strcmp(key,"OK"))self->wifi_->submitPassword();
    else if(!std::strcmp(key,LV_SYMBOL_CLOSE))self->wifi_->cancelPassword();
    else lv_textarea_add_text(self->passwordInput_,key);
    self->renderMenu();
}
void ThermostatScreen::clicked(lv_event_t* event){static_cast<ThermostatScreen*>(lv_event_get_user_data(event))->press();}
void ThermostatScreen::press(){if(wifi_->page()==WifiSetup::Page::Password)wifi_->submitPassword();else wifi_->press();renderMenu();}
bool ThermostatScreen::rotate(int steps){if(wifi_->page()==WifiSetup::Page::Password){int pos=lv_textarea_get_cursor_pos(passwordInput_);lv_textarea_set_cursor_pos(passwordInput_,std::max(0,pos+steps));return true;}bool consumed=wifi_->rotate(steps);if(consumed){renderMenu();if(wifi_->scrollable())animateMenu(steps>0?1:-1);}return consumed;}
void ThermostatScreen::animateMenu(int direction){
    const int positions[]={36,49,66};lv_obj_t* objects[]={menuPrevious_,menuChoice_,menuNext_};
    for(int i=0;i<3;i++){
        lv_anim_t animation;lv_anim_init(&animation);lv_anim_set_var(&animation,objects[i]);
        int y=diameter_*positions[i]/100;lv_anim_set_values(&animation,y+direction*diameter_/35,y);lv_anim_set_duration(&animation,150);
        lv_anim_set_exec_cb(&animation,[](void* obj,int32_t value){lv_obj_set_y(static_cast<lv_obj_t*>(obj),value);});
        lv_anim_set_path_cb(&animation,lv_anim_path_ease_out);lv_anim_start(&animation);
    }
}
void ThermostatScreen::renderMenu(){
    const auto page=wifi_->page();bool changed=lastPage_!=static_cast<int>(page);lastPage_=static_cast<int>(page);
    if(page==WifiSetup::Page::Home){lv_obj_add_flag(menu_,LV_OBJ_FLAG_HIDDEN);return;}
    lv_obj_remove_flag(menu_,LV_OBJ_FLAG_HIDDEN);const bool password=page==WifiSetup::Page::Password,portal=page==WifiSetup::Page::Portal,scroll=wifi_->scrollable();
    if(changed){
        keyboardPressed_=false;previewKey(LV_BUTTONMATRIX_BUTTON_NONE);
        lv_timer_set_period(lv_display_get_refr_timer(lv_obj_get_display(menu_)),password?16:LV_DEF_REFR_PERIOD);
        for(auto* obj:{selectedRow_,menuPrevious_,menuNext_}){if(scroll)lv_obj_remove_flag(obj,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(obj,LV_OBJ_FLAG_HIDDEN);}
        lv_obj_align(menuTitle_,LV_ALIGN_TOP_MID,0,diameter_*(password?22:16)/100);
        lv_obj_align(menuBody_,LV_ALIGN_TOP_MID,0,diameter_*(password?37:portal?24:scroll?26:27)/100);
        lv_obj_set_height(menuBody_,diameter_*(password?30:portal?30:scroll?8:20)/100);
        lv_obj_set_width(menuBody_,diameter_*(password?62:76)/100);
        lv_obj_set_style_text_font(menuBody_,password||scroll||diameter_<400?&lv_font_montserrat_12:&lv_font_montserrat_20,0);
        lv_obj_align(menuChoice_,LV_ALIGN_TOP_MID,0,diameter_*(password?70:portal?56:49)/100);
        lv_obj_set_height(menuChoice_,diameter_*(portal?24:18)/100);
        lv_label_set_long_mode(menuChoice_,scroll?LV_LABEL_LONG_SCROLL_CIRCULAR:LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(menuChoice_,portal?&lv_font_montserrat_48:scroll?(diameter_>=400?&lv_font_montserrat_32:&lv_font_montserrat_20):(diameter_>=400?&lv_font_montserrat_20:&lv_font_montserrat_12),0);
        lv_obj_align(menuHelp_,LV_ALIGN_TOP_MID,0,diameter_*(password?79:portal?81:79)/100);lv_obj_set_height(menuHelp_,diameter_*18/100);
        lv_obj_align(menuPrevious_,LV_ALIGN_TOP_MID,0,diameter_*36/100);lv_obj_align(menuNext_,LV_ALIGN_TOP_MID,0,diameter_*66/100);
        for(auto* obj:{keyboard_,passwordInput_}){if(password)lv_obj_remove_flag(obj,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(obj,LV_OBJ_FLAG_HIDDEN);}
        if(password){
            lv_obj_add_flag(menuChoice_,LV_OBJ_FLAG_HIDDEN);
            lv_obj_align(menuTitle_,LV_ALIGN_TOP_MID,0,diameter_*13/100);
            lv_obj_align(menuBody_,LV_ALIGN_TOP_MID,0,diameter_*22/100);
            lv_obj_set_height(menuBody_,diameter_*7/100);
            lv_obj_set_style_text_font(menuBody_,diameter_>=400?&lv_font_montserrat_20:&lv_font_montserrat_12,0);
            lv_obj_align(menuHelp_,LV_ALIGN_TOP_MID,0,diameter_*84/100);
            lv_obj_set_width(menuHelp_,diameter_*60/100);
            lv_obj_set_height(menuHelp_,diameter_*10/100);
            setKeyboardMode(0);
            lv_textarea_set_text(passwordInput_,wifi_->passwordText().c_str());
            lv_textarea_set_cursor_pos(passwordInput_,LV_TEXTAREA_CURSOR_LAST);
        }else{
            lv_obj_remove_flag(menuChoice_,LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_width(menuHelp_,diameter_*73/100);
            lv_textarea_set_text(passwordInput_,"");
        }
    }
    text(menuTitle_,wifi_->title());text(menuBody_,password?wifi_->networkName():scroll?"Tourner pour choisir":wifi_->body());
    text(menuChoice_,scroll?wifi_->option():wifi_->choice());text(menuHelp_,password?(wifi_->help()=="Au moins 8 caracteres"?wifi_->help():std::to_string(wifi_->passwordLength())+"/63 caracteres - OK : connecter"):scroll?"Tourner pour defiler\nAppuyer pour choisir":wifi_->help());
    if(scroll){text(menuPrevious_,wifi_->option(-1));text(menuNext_,wifi_->option(1));}
}
void ThermostatScreen::marker(lv_obj_t* obj,double temperature,int radius){
    double angle=(135+270*(std::clamp(temperature,double(dialMin),double(dialMax))-dialMin)/(dialMax-dialMin))*3.141592653589793/180;
    lv_obj_set_pos(obj,diameter_/2+static_cast<int>(std::round(radius*std::cos(angle)))-lv_obj_get_width(obj)/2,diameter_/2+static_cast<int>(std::round(radius*std::sin(angle)))-lv_obj_get_height(obj)/2);
}
void ThermostatScreen::drawWeatherIcon(lv_event_t* event){
    auto* self=static_cast<ThermostatScreen*>(lv_event_get_user_data(event));
    lv_area_t bounds;lv_obj_get_coords(lv_event_get_target_obj(event),&bounds);auto* layer=lv_event_get_layer(event);
    double scale=lv_area_get_width(&bounds)/58.0;
    auto circle=[&](int x,int y,int radius,uint32_t color){lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=lv_color_hex(color);d.bg_opa=LV_OPA_COVER;d.radius=LV_RADIUS_CIRCLE;lv_area_t a={bounds.x1+int((x-radius)*scale),bounds.y1+int((y-radius)*scale),bounds.x1+int((x+radius)*scale),bounds.y1+int((y+radius)*scale)};lv_draw_rect(layer,&d,&a);};
    auto line=[&](int x1,int y1,int x2,int y2,uint32_t color){lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);d.p1={float(bounds.x1+x1*scale),float(bounds.y1+y1*scale)};d.p2={float(bounds.x1+x2*scale),float(bounds.y1+y2*scale)};d.color=lv_color_hex(color);d.width=std::max(1,int(3*scale));d.round_start=true;d.round_end=true;lv_draw_line(layer,&d);};
    const int code=self->weatherCode_;bool snow=(code>=71&&code<=77)||code==85||code==86,rain=(code>=51&&code<=67)||(code>=80&&code<=82),storm=code>=95;
    if(code>=0&&code<=2){
        int x=code==0?29:19,y=code==0?28:19,r=code==0?12:9;circle(x,y,r,0xffd18c);
        for(int i=0;i<8;i++){double angle=i*3.141592653589793/4;line(x+int((r+5)*std::cos(angle)),y+int((r+5)*std::sin(angle)),x+int((r+10)*std::cos(angle)),y+int((r+10)*std::sin(angle)),0xffd18c);}
    }
    if(code!=0){
        const int lift=rain||snow||storm||code==45||code==48?5:0;const uint32_t cloud=code<0?0x739787:0xc9dedb;
        circle(18,30-lift,10,cloud);circle(32,25-lift,14,cloud);circle(44,32-lift,10,cloud);
        line(18,36-lift,44,36-lift,cloud);
        if(rain)for(int x:{17,30,43})line(x,44,x-3,51,cyan);
        if(snow)for(int x:{17,31,45}){line(x,44,x,52,cyan);line(x-3,46,x+3,50,cyan);line(x-3,50,x+3,46,cyan);}
        if(storm){line(33,38,25,46,0xffd18c);line(25,46,35,46,0xffd18c);line(35,46,28,54,0xffd18c);}
        if(code==45||code==48){line(12,44,47,44,0x9bbbaa);line(18,51,42,51,0x9bbbaa);}
    }
}
void ThermostatScreen::positionSetpoint(bool weatherVisible){
    weatherVisible_=weatherVisible;
    lv_obj_align(setpointCaption_,LV_ALIGN_TOP_MID,0,diameter_*(weatherVisible?335:390)/1000);
    lv_obj_align(target_,LV_ALIGN_TOP_MID,0,diameter_*(weatherVisible?375:430)/1000);
}
void ThermostatScreen::renderWeather(const WeatherSnapshot& value){
    if(value.state=="disabled"){
        lv_obj_add_flag(weatherPanel_,LV_OBJ_FLAG_HIDDEN);
        if(weatherVisible_)positionSetpoint(false);
        return;
    }
    lv_obj_remove_flag(weatherPanel_,LV_OBJ_FLAG_HIDDEN);
    if(!weatherVisible_)positionSetpoint(true);
    const int code=value.available?value.code:-1;
    if(weatherCode_!=code){weatherCode_=code;lv_obj_invalidate(weatherIcon_);}
    char summary[80];
    if(value.available)std::snprintf(summary,sizeof(summary),"%s%.1f°  %s",value.stale?"~ ":"",value.temperature,weatherDescription(value.code).c_str());
    else std::snprintf(summary,sizeof(summary),"Meteo indisponible");
    text(weatherSummary_,summary);
    lv_obj_set_style_text_color(weatherSummary_,lv_color_hex(value.available?0xe2eee7:0x9bbbaa),0);
    char daily[64]={0};
    if(value.available&&value.dailyAvailable)std::snprintf(daily,sizeof(daily),"Min %.0f°  Max %.0f°",value.minimum,value.maximum);
    text(weatherDaily_,daily);
    const auto* summaryFont=lv_obj_get_style_text_font(weatherSummary_,0);
    const auto* dailyFont=lv_obj_get_style_text_font(weatherDaily_,0);
    int width=std::max(
        static_cast<int>(lv_text_get_width(summary,std::strlen(summary),summaryFont,0)),
        static_cast<int>(lv_text_get_width(daily,std::strlen(daily),dailyFont,0)));
    width=std::clamp(width,diameter_*18/100,diameter_*49/100);
    if(width!=weatherWidth_){
        weatherWidth_=width;const int icon=diameter_*11/100,gap=diameter_*3/100;
        lv_obj_set_width(weatherPanel_,icon+gap+width);lv_obj_align(weatherPanel_,LV_ALIGN_TOP_MID,0,diameter_*59/100);
        for(auto* item:{weatherSummary_,weatherDaily_})lv_obj_set_width(item,width);
        lv_obj_set_pos(weatherSummary_,icon+gap,0);
        lv_obj_set_pos(weatherDaily_,icon+gap,diameter_*6/100);
    }
}
void ThermostatScreen::render(const State& state){
    char value[80];std::snprintf(value,sizeof(value),"%.1f°",state.setpoint);text(target_,value);
    const uint32_t tickNow=lv_tick_get();
    if(state.setpoint!=lastSetpoint_){
        if(lastSetpoint_>-900)setpointHighlightUntil_=tickNow+1500;
        lastSetpoint_=state.setpoint;
        lv_color_t color=temperatureColor(state.setpoint);lv_obj_set_style_bg_color(setMarker_,color,0);lv_obj_set_style_shadow_color(setMarker_,color,0);
        marker(setMarker_,state.setpoint,diameter_*46/100);
    }
    const bool highlight=setpointHighlightUntil_!=0&&int32_t(tickNow-setpointHighlightUntil_)<0;
    if(!highlight)setpointHighlightUntil_=0;
    lv_obj_set_style_text_color(setpointCaption_,lv_color_hex(highlight?gold:0x8ab5a2),0);
    if(state.sensorOnline&&state.measurement){
        std::snprintf(value,sizeof(value),"%.1f °C  |  %.0f %%",state.measurement->temperature,state.measurement->humidity);
        text(ambient_,value);
        lv_obj_set_style_text_color(ambient_,lv_color_hex(cyan),0);
        lv_obj_remove_flag(actualArc_,LV_OBJ_FLAG_HIDDEN);lv_obj_remove_flag(actualMarker_,LV_OBJ_FLAG_HIDDEN);
        lv_arc_set_value(actualArc_,static_cast<int>(std::lround(std::clamp(state.measurement->temperature,double(dialMin),double(dialMax))*10)));
        marker(actualMarker_,state.measurement->temperature,diameter_*41/100);
    }else{
        text(ambient_,"Sonde indisponible");
        lv_obj_set_style_text_color(ambient_,lv_color_hex(0xffb454),0);
        lv_obj_add_flag(actualArc_,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(actualMarker_,LV_OBJ_FLAG_HIDDEN);
    }
    const int visual=!state.sensorOnline?2:state.heatingRequested?1:0;
    text(heating_,visual==2?"REPLI CONFORT":visual==1?"CHAUFFAGE":"EN VEILLE");
    if(visual!=lastHeatingVisual_){
        lastHeatingVisual_=visual;
        const uint32_t bg=visual==2?0x3b2814:visual==1?0x3f2218:0x163128;
        const uint32_t border=visual==2?0xd4883a:visual==1?0xe8744a:0x366654;
        const uint32_t fg=visual==2?0xffc878:visual==1?0xffad85:0x9bbbaa;
        lv_obj_set_style_bg_color(heatingBadge_,lv_color_hex(bg),0);
        lv_obj_set_style_border_color(heatingBadge_,lv_color_hex(border),0);
        lv_obj_set_style_text_color(heating_,lv_color_hex(fg),0);
    }
    const bool connected=!wifi_->connectedSsid().empty(),connecting=wifi_->connecting();
    text(wifiLabel_,connected?(wifi_->simulated()?"WI-FI DEMO":"WI-FI OK"):connecting?"WI-FI ...":"WI-FI OFF");
    lv_obj_set_style_bg_color(wifiDot_,lv_color_hex(connected?0x5ee09e:connecting?gold:0x557c70),0);
    const bool pulseWifi=!connected;
    if(pulseWifi!=wifiPulsing_){
        wifiPulsing_=pulseWifi;
        lv_anim_delete(wifiDot_,nullptr);
        if(pulseWifi){
            lv_anim_t anim;lv_anim_init(&anim);lv_anim_set_var(&anim,wifiDot_);
            lv_anim_set_values(&anim,LV_OPA_COVER,70);lv_anim_set_duration(&anim,600);
            lv_anim_set_playback_duration(&anim,600);lv_anim_set_repeat_count(&anim,LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_exec_cb(&anim,[](void* obj,int32_t opa){lv_obj_set_style_bg_opa(static_cast<lv_obj_t*>(obj),static_cast<lv_opa_t>(opa),0);});
            lv_anim_set_path_cb(&anim,lv_anim_path_ease_in_out);
            lv_anim_start(&anim);
        }else lv_obj_set_style_bg_opa(wifiDot_,LV_OPA_COVER,0);
    }
    renderMenu();
}
}
