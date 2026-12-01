#pragma once
#ifdef THERMOSTAT_ELECROW_21
#include <cstdint>
namespace thermostat {
// DHE03921D, manufacturer Board21.h / RotaryScreen_2_1 at ab19dc1ac4f3ebadc72ac42a9c80797d6870720e.
class Elecrow21 {
public:
 bool begin();
 int takeSteps();
 bool takePress();
 void tick();
private:
 bool rawButton_=true,stableButton_=true,pressed_=false,rotated_=false,click_=false;
 uint32_t buttonChanged_=0,lastButtonRead_=0;
};
}
#endif
