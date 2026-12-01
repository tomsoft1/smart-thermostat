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
private:
 uint32_t lastActivity_=0;
};
}
