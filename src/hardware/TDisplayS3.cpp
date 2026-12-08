#ifdef THERMOSTAT_TDISPLAY_S3
#include "hardware/TDisplayS3.h"
#include "DisplayIdle.h"
#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <lvgl.h>
namespace thermostat {
namespace {
// Official LilyGO T-Display-S3 Arduino_GFXDemo and factory/pin_config.h.
Arduino_ESP32PAR8Q bus(7,6,8,9,39,40,41,42,45,46,47,48);
Arduino_ST7789 display(&bus,5,1,true,170,320,35,0,35,0);
DisplayIdle idle;uint8_t brightness=204;
void applyBrightness(uint32_t now){auto next=idle.brightness(now);if(next!=brightness){brightness=next;ledcWrite(38,next);}}
}
bool TDisplayS3::begin(){
 if(!psramFound()){Serial.println("[board] PSRAM absent: initialization stopped");return false;}
 Serial.printf("[board] PSRAM %u bytes\n",ESP.getPsramSize());
 pinMode(15,OUTPUT);digitalWrite(15,HIGH);
 pinMode(38,OUTPUT);ledcAttach(38,5000,8);ledcWrite(38,204);
 pinMode(0,INPUT_PULLUP);pinMode(14,INPUT_PULLUP);
 Wire.begin(18,17);Wire.setTimeOut(20);
 if(!display.begin()){Serial.println("[board] ST7789 initialization failed");return false;}
 display.fillScreen(0);lv_init();lv_tick_set_cb(millis);
 constexpr size_t bytes=320*30*sizeof(uint16_t);
 auto* buffer=heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(!buffer){Serial.println("[board] LVGL draw buffer allocation failed");return false;}
 auto* screen=lv_display_create(320,170);lv_display_set_color_format(screen,LV_COLOR_FORMAT_RGB565);
 lv_display_set_buffers(screen,buffer,nullptr,bytes,LV_DISPLAY_RENDER_MODE_PARTIAL);
 lv_display_set_flush_cb(screen,[](lv_display_t* d,const lv_area_t* area,uint8_t* pixels){
  display.draw16bitRGBBitmap(area->x1,area->y1,reinterpret_cast<uint16_t*>(pixels),area->x2-area->x1+1,area->y2-area->y1+1);lv_display_flush_ready(d);
 });
 idle.activity(millis());Serial.println("[board] ST7789 320x170 initialized; buttons=ready");return true;
}
void TDisplayS3::tick(){
 const auto now=millis();bool minus=!digitalRead(0),plus=!digitalRead(14);
 if(minus||plus){if(idle.brightness(now)!=204)waking_=true;idle.activity(now);}
 input_.update(minus,plus,now,!waking_);
 if(!minus&&!plus)waking_=false;
 applyBrightness(now);
}
}
#endif
