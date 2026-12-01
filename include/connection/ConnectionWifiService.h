#pragma once
#include "Connection.h"
namespace thermostat {
// Physical encoder and browser use the same network queue/configuration.
class ConnectionWifiService final:public WifiService {
public:
 explicit ConnectionWifiService(ConnectionManager& manager,bool simulated):manager_(manager),simulated_(simulated){}
 void scan(uint32_t) override{generation_=manager_.scanGeneration();status_=manager_.requestWifiScan()?WifiStatus::Scanning:WifiStatus::Failed;}
 void connect(const WifiNetwork& n,const std::string& password,uint32_t) override{status_=manager_.requestWifiConnection(n,password)?WifiStatus::Connecting:WifiStatus::Failed;}
 void cancel() override{manager_.cancelWifi();status_=manager_.report().ssid.empty()?WifiStatus::Idle:WifiStatus::Connected;}
 void tick(uint32_t) override{
  auto report=manager_.report();
  if(status_==WifiStatus::Scanning){if(manager_.scanGeneration()!=generation_){networks_=manager_.wifiNetworks();status_=manager_.wifiScanFailed()?WifiStatus::Failed:WifiStatus::Ready;}return;}
  if(status_==WifiStatus::Ready)return;
  if(report.wifi=="connecting")status_=WifiStatus::Connecting;else if(report.wifi=="connected")status_=WifiStatus::Connected;else if(report.wifi=="error")status_=WifiStatus::Failed;
 }
 WifiStatus status() const override{return status_;}
 const std::vector<WifiNetwork>& networks() const override{return networks_;}
 std::string connectedSsid() const override{return manager_.report().ssid;}
 std::string localHostname() const override{auto host=manager_.report().hostname;return host.empty()?manager_.config().hostname:host;}
 bool simulated() const override{return simulated_;}
private:
 ConnectionManager& manager_;bool simulated_;WifiStatus status_=WifiStatus::Idle;uint32_t generation_=0;std::vector<WifiNetwork> networks_;
};
}
