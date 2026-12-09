#pragma once
// Compile-time adapters only; both devices run the same firmware setup()/loop().
#if defined(THERMOSTAT_ELECROW_21)
#include "hardware/Elecrow21.h"
#include "ThermostatScreen.h"
namespace thermostat::target {
using Board=Elecrow21;using Screen=ThermostatScreen;
constexpr const char* name="DHE03921D";
constexpr int width=480,sda=38,scl=39;
}
#elif defined(THERMOSTAT_TDISPLAY_S3)
#include "hardware/TDisplayS3.h"
#include "ui/TDisplayS3Screen.h"
namespace thermostat::target {
using Board=TDisplayS3;using Screen=TDisplayS3Screen;
constexpr const char* name="LILYGO T-Display S3";
constexpr int width=320,sda=18,scl=17;
}
#endif
