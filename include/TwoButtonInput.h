#pragma once
#include <cstdint>
namespace thermostat {
// Debounced short clicks adjust the target; a single long gesture opens the UI.
// A wake-only gesture remains ineligible until released, even after brightness rises.
class TwoButtonInput {
 struct Button {bool raw=false,stable=false,eligible=false;uint32_t changed=0,pressed=0;};
 Button buttons_[2];bool longSent_=false,press_=false;int steps_=0;
public:
 void update(bool minus,bool plus,uint32_t now,bool accept=true){
  const bool down[]={minus,plus};
  for(int i=0;i<2;i++){
   auto& b=buttons_[i];if(!accept)b.eligible=false;
   if(down[i]!=b.raw){b.raw=down[i];b.changed=now;}
   if(b.stable!=b.raw&&uint32_t(now-b.changed)>=30){
    b.stable=b.raw;
    if(b.stable){b.pressed=now;b.eligible=accept&&!longSent_;}
    else{if(b.eligible&&!longSent_)steps_+=i==0?-1:1;b.eligible=false;}
   }
  }
  for(auto& b:buttons_)if(b.stable&&b.eligible&&!longSent_&&uint32_t(now-b.pressed)>=700){
   press_=true;longSent_=true;for(auto& other:buttons_)other.eligible=false;
  }
  if(!buttons_[0].stable&&!buttons_[1].stable)longSent_=false;
 }
 int takeSteps(){int value=steps_;steps_=0;return value;}
 bool takePress(){bool value=press_;press_=false;return value;}
};
}
