#pragma once
#ifdef ARDUINO_ARCH_ESP32
#include "Connection.h"
#include <memory>
namespace thermostat {
// Own this for the entire application lifetime, after WiFi and the UI are initialized.
class EspConnectionRuntime {
public:
 static ConnectionConfig loadConfig();
 static std::string apName();
 explicit EspConnectionRuntime(ConnectionManager&);
 ~EspConnectionRuntime();
 bool start();
private:
 struct Impl;std::unique_ptr<Impl> impl_;
};
}
#endif
