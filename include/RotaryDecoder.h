#pragma once
#include <cstdint>
namespace thermostat {
// DHE03921D has a detent at both 00 and 11: two valid transitions per
// physical click. Reversing contact bounce cancels partial movement.
class RotaryDecoder {
public:
    explicit RotaryDecoder(uint8_t initial):previous_(initial&3){}
    int update(uint8_t current){
        static constexpr int8_t delta[]={0,1,-1,0,-1,0,0,1,1,0,0,-1,0,-1,1,0};
        current&=3;
        if((previous_^current)==3)partial_=0; // Missed/invalid transition.
        else partial_+=delta[(previous_<<2)|current];
        previous_=current;
        if(partial_>=2 && (current==0 || current==3)){partial_=0;return 1;}
        if(partial_<=-2 && (current==0 || current==3)){partial_=0;return -1;}
        return 0;
    }
private:
    uint8_t previous_;
    int partial_=0;
};
}
