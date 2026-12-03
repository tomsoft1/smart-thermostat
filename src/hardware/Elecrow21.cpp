#include "hardware/Elecrow21.h"
#include "RotaryDecoder.h"
#include "DisplayIdle.h"
#ifdef THERMOSTAT_ELECROW_21
#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <Adafruit_CST8XX.h>
#include <PCF8574.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <atomic>
namespace thermostat {
namespace {
constexpr int sda=38,scl=39,encoderA=42,encoderB=4,backlight=6;
PCF8574 expander(0x21);
Adafruit_CST8XX touch;
Arduino_SWSPI commandBus(GFX_NOT_DEFINED,16,2,1,GFX_NOT_DEFINED);
#ifdef THERMOSTAT_MATTER
constexpr size_t bounceRows=5; // Two DMA bounce buffers: reserve radio RAM.
#else
constexpr size_t bounceRows=20;
#endif
Arduino_ESP32RGBPanel panel(40,7,15,41,
 46,3,8,18,17,14,13,12,11,10,9,5,45,48,47,21,
 1,10,4,20,1,10,4,20,0,12000000,false,0,0,480*bounceRows);
Arduino_RGB_Display display(480,480,&panel,0,true,&commandBus,GFX_NOT_DEFINED,
 st7701_type5_init_operations,sizeof(st7701_type5_init_operations));
DisplayIdle displayIdle;
uint8_t currentBrightness=204;
void applyBrightness(uint32_t now){
 auto brightness=displayIdle.brightness(now);
 if(brightness!=currentBrightness){currentBrightness=brightness;ledcWrite(backlight,brightness);}
}
void userActivity(){auto now=millis();displayIdle.activity(now);applyBrightness(now);}
std::atomic<int> steps{0};
void encoderTask(void*){
 auto phase=[](){return static_cast<uint8_t>((digitalRead(encoderA)<<1)|digitalRead(encoderB));};
 RotaryDecoder decoder(phase());
 for(;;){int step=decoder.update(phase());if(step)steps.fetch_add(step);vTaskDelay(pdMS_TO_TICKS(1));}
}
void readTouch(lv_indev_t*,lv_indev_data_t* data){
 bool down=touch.touched();
 bool accepted=displayIdle.acceptTouch(down,millis());applyBrightness(millis());
 if(!accepted){data->state=LV_INDEV_STATE_RELEASED;return;}
 auto p=touch.getPoint(0);data->point.x=constrain(p.x,0,479);data->point.y=constrain(p.y,0,479);data->state=LV_INDEV_STATE_PRESSED;
}
}
bool Elecrow21::begin(){
 if(!psramFound()){Serial.println("[board] PSRAM absent: initialization stopped");return false;}
 Serial.printf("[board] PSRAM %u bytes\n",ESP.getPsramSize());
 Wire.begin(sda,scl);Wire.setTimeOut(20);
 expander.pinMode(P0,OUTPUT);expander.pinMode(P2,OUTPUT);expander.pinMode(P3,OUTPUT);expander.pinMode(P4,OUTPUT);expander.pinMode(P5,INPUT_PULLUP);
 if(!expander.begin()){Serial.println("[board] PCF8574 not detected at 0x21");return false;}
 // Manufacturer's power/reset sequence; delays occur only during startup.
 expander.digitalWrite(P3,HIGH);delay(50);expander.digitalWrite(P4,LOW);delay(100);expander.digitalWrite(P4,HIGH);delay(100);
 expander.digitalWrite(P0,LOW);delay(100);expander.digitalWrite(P0,HIGH);delay(100);expander.digitalWrite(P2,HIGH);
 pinMode(backlight,OUTPUT);ledcAttach(backlight,5000,8);ledcWrite(backlight,204);
 if(!display.begin()){Serial.println("[board] LCD initialization failed");return false;}
 commandBus.beginWrite();commandBus.writeCommand(0x36);commandBus.write(0x08);commandBus.endWrite();display.fillScreen(0);
 bool touchFound=touch.begin(&Wire,0x15);Serial.printf("[board] ST7701 480x480 initialized; touch=%s\n",touchFound?"ready":"absent");
 lv_init();lv_tick_set_cb(millis);
 constexpr size_t bytes=480*40*sizeof(uint16_t);
 // Flush is synchronous: one fast internal buffer avoids PSRAM contention
 // with the continuously scanned RGB framebuffer. Keep the LVGL pool external.
#ifdef THERMOSTAT_MATTER
 // Leave internal RAM for Wi-Fi/BLE and Matter task stacks.
 auto* buffer1=heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
 auto* buffer1=heap_caps_malloc(bytes,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
#endif
 if(!buffer1)buffer1=heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(!buffer1){Serial.println("[board] LVGL draw buffer allocation failed");return false;}
 auto* screen=lv_display_create(480,480);lv_display_set_color_format(screen,LV_COLOR_FORMAT_RGB565);
 lv_display_set_buffers(screen,buffer1,nullptr,bytes,LV_DISPLAY_RENDER_MODE_PARTIAL);
 lv_display_set_flush_cb(screen,[](lv_display_t* d,const lv_area_t* area,uint8_t* pixels){
  // Manufacturer's Core-3 RGB path exchanges R/B; keep G and byte order intact.
  auto* colors=reinterpret_cast<uint16_t*>(pixels);const int count=(area->x2-area->x1+1)*(area->y2-area->y1+1);
  for(int i=0;i<count;i++){const uint16_t color=colors[i];colors[i]=(color&0x07e0)|((color&0x001f)<<11)|(color>>11);}
  display.draw16bitRGBBitmap(area->x1,area->y1,colors,area->x2-area->x1+1,area->y2-area->y1+1);lv_display_flush_ready(d);
 });
 if(touchFound){auto* input=lv_indev_create();lv_indev_set_type(input,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(input,readTouch);lv_timer_set_period(lv_indev_get_read_timer(input),10);}
 pinMode(encoderA,INPUT_PULLUP);pinMode(encoderB,INPUT_PULLUP);
 if(xTaskCreate(encoderTask,"rotary",2048,nullptr,2,nullptr)!=pdPASS)return false;
 displayIdle.activity(millis());rawButton_=stableButton_=expander.digitalRead(P5,true);return true;
}
int Elecrow21::takeSteps(){int value=steps.exchange(0);if(value)userActivity();if(value && pressed_)rotated_=true;return value;}
void Elecrow21::tick(){
 uint32_t now=millis();applyBrightness(now);if(uint32_t(now-lastButtonRead_)<10)return;lastButtonRead_=now;
 bool value=expander.digitalRead(P5,true);
 if(!value)userActivity();
 if(value!=rawButton_){rawButton_=value;buttonChanged_=now;}
 if(rawButton_!=stableButton_ && uint32_t(now-buttonChanged_)>=50){
  stableButton_=rawButton_;
  if(!stableButton_){pressed_=true;rotated_=false;}
  else{if(pressed_&&!rotated_)click_=true;pressed_=false;}
 }
}
bool Elecrow21::takePress(){bool value=click_;click_=false;return value;}
}
#endif
