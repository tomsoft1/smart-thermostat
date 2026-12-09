#pragma once
#ifdef THERMOSTAT_TDISPLAY_S3
#include <cstdint>
#include "TwoButtonInput.h"
namespace thermostat {
class TDisplayS3 {
public:
 bool begin();void tick();
 int takeSteps(){return input_.takeSteps();}
 bool takePress(){return input_.takePress();}
private:
 TwoButtonInput input_;bool waking_=false;
};
}
#endif
