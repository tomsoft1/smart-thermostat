#pragma once
#ifdef ARDUINO_ARCH_ESP32
#include "WifiSetup.h"
namespace thermostat {
// Call exclusively from the application's main task; scan/connect are asynchronous.
class Esp32WifiService final : public WifiService {
public:
    void scan(uint32_t now) override;
    void connect(const WifiNetwork&,const std::string&,uint32_t now) override;
    void cancel() override;
    void tick(uint32_t now) override;
    WifiStatus status() const override{return status_;}
    const std::vector<WifiNetwork>& networks() const override{return networks_;}
    std::string connectedSsid() const override;
    bool simulated() const override{return false;}
private:
    WifiStatus status_=WifiStatus::Idle;
    uint32_t started_=0;
    std::vector<WifiNetwork> networks_;
};
}
#endif
