#include "TwoButtonInput.h"
#include <cassert>
#include <iostream>
using thermostat::TwoButtonInput;
int main(){
 TwoButtonInput b;
 b.update(true,false,0);b.update(false,false,10);b.update(false,false,50);assert(b.takeSteps()==0);
 b.update(true,false,100);b.update(true,false,131);b.update(false,false,180);b.update(false,false,211);assert(b.takeSteps()==-1);assert(!b.takePress());
 b.update(false,true,300);b.update(false,true,331);b.update(false,false,400);b.update(false,false,431);assert(b.takeSteps()==1);
 b.update(true,true,500);b.update(true,true,531);b.update(true,true,1232);assert(b.takePress());assert(!b.takePress());b.update(true,true,2500);assert(!b.takePress());b.update(false,false,2600);b.update(false,false,2631);assert(b.takeSteps()==0);
 // Brightness returns immediately, but the original wake gesture stays consumed.
 b.update(false,true,3000,false);b.update(false,true,3031,false);b.update(false,true,3800,true);assert(!b.takePress());b.update(false,false,3900,true);b.update(false,false,3931,true);assert(b.takeSteps()==0);
 b.update(false,true,4000);b.update(false,true,4031);b.update(false,false,4100);b.update(false,false,4131);assert(b.takeSteps()==1);
 std::cout<<"Two buttons: debounce, +/- clicks, one long gesture, wake-only press passed\n";
}
