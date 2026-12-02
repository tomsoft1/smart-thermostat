#pragma once
#include <cstdint>
namespace thermostat {
class DisplayIdle {
public:
 void activity(uint32_t now) { lastActivity_=now; }
 uint8_t brightness(uint32_t now) const {
  const uint32_t elapsed=now-lastActivity_;
  return elapsed>=300000u ? 0 : elapsed>=120000u ? 40 : 204;
 }
 // A wake gesture stays consumed until the finger is released.
 bool acceptTouch(bool down,uint32_t now) {
  if(!down){suppressTouch_=false;return false;}
  if(brightness(now)!=204)suppressTouch_=true;
  activity(now);return !suppressTouch_;
 }
private:
 bool suppressTouch_=false;
 uint32_t lastActivity_=0;
};
}
