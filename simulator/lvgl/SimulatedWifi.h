#pragma once
#include "WifiSetup.h"
namespace thermostat {
class SimulatedWifi final : public WifiService {
public:
    void scan(uint32_t now) override{status_=WifiStatus::Scanning;started_=now;}
    void connect(const WifiNetwork& network,const std::string& password,uint32_t now) override{
        connected_.clear();pending_=network.ssid;success_=!network.secured || password=="thermostat";status_=WifiStatus::Connecting;started_=now;
    }
    void cancel() override{status_=connected_.empty()?WifiStatus::Idle:WifiStatus::Connected;}
    void tick(uint32_t now) override{
        if(status_==WifiStatus::Scanning && uint32_t(now-started_)>=800){networks_={{"Maison (demo)",-42,true},{"Atelier (demo)",-65,true},{"Invite ouvert (demo)",-72,false}};status_=WifiStatus::Ready;}
        if(status_==WifiStatus::Connecting && uint32_t(now-started_)>=1200){
            status_=success_?WifiStatus::Connected:WifiStatus::Failed;
            if(success_)connected_=pending_;
        }
    }
    WifiStatus status() const override{return status_;}
    const std::vector<WifiNetwork>& networks() const override{return networks_;}
    std::string connectedSsid() const override{return connected_;}
    bool simulated() const override{return true;}
private:
    WifiStatus status_=WifiStatus::Idle;uint32_t started_=0;bool success_=false;
    std::string connected_,pending_;std::vector<WifiNetwork> networks_;
};
}
