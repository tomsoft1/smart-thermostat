#pragma once
#include "Thermostat.h"
#include "WifiSetup.h"
#include "ConnectionPortal.h"
#include <ArduinoJson.h>
#include <deque>
#include <memory>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
namespace thermostat {
struct ConnectionConfig {
    std::string wifiSsid,wifiPassword;
    bool wifiOpen=false;
    std::string shellyHost,shellyPassword;
    int shellyPort=80,relayId=0,watchdogId=-1;
    bool inverted=true,shellyEnabled=false,simulateShelly=true;
    std::string mqttHost,mqttUser,mqttPassword,mqttCa,deviceId="thermostat-sim";
    int mqttPort=8883;
    bool mqttEnabled=false,mqttTls=true;
};
std::string configJson(const ConnectionConfig&,bool secrets=false);
bool mergeConfig(const ConnectionConfig&,const std::string&,ConnectionConfig&,std::string& error);
std::string watchdogCode(const ConnectionConfig&);
std::string watchdogMarker(const ConnectionConfig&);
std::string relayFingerprint(const ConnectionConfig&);
struct ConnectionReport {
    std::string wifi="idle",wifiDetail="Non connecte",ssid,ip;
    std::string shelly="idle",shellyDetail="Non configure",device;
    std::string mqtt="idle",mqttDetail="Desactive";
    bool watchdogReady=false,shellyOnline=false,mqttOnline=false;
    std::optional<bool> actualRelay;
};
struct ConnectionJob {std::string kind;ConnectionConfig config;uint32_t revision;std::shared_ptr<std::atomic<bool>> cancelled=std::make_shared<std::atomic<bool>>(false);};
struct JobResult {bool ok=false;std::string detail;std::vector<WifiNetwork> networks;int watchdogId=-1;};
struct ApiResponse {int status;std::string body;};
class ConfigStore {
public:virtual ~ConfigStore()=default;
    virtual bool save(const ConnectionConfig&)=0;
};
class ConnectionBackend {
public:virtual ~ConnectionBackend()=default;
    virtual bool simulated() const=0;
    virtual std::string address() const=0;
    virtual void provisioning(bool active,const std::string& code)=0;
    virtual JobResult run(const ConnectionJob&)=0;
    virtual ConnectionReport tick(const ConnectionConfig&,const State&)=0;
    virtual std::optional<double> takeMqttSetpoint()=0;
};
class ConnectionManager final : public ConnectionPortal {
public:
    ConnectionManager(ConnectionConfig initial,bool simulated,std::string address,std::string name);
    void open() override;void close() override;
    bool active() const override;
    std::string address() const override;
    std::string accessCode() const override;
    std::string networkName() const override;
    ApiResponse api(const std::string& method,const std::string& path,const std::string& body,const std::string& bearer);
    void process(ConnectionBackend&,ConfigStore&); // network worker only, never LVGL task
    void publishState(const State&);
    std::optional<double> takeSetpoint();
    void cancelWifi();
    bool requestWifiScan();
    bool requestWifiConnection(const WifiNetwork&,const std::string&);
    std::vector<WifiNetwork> wifiNetworks() const;
    uint32_t scanGeneration() const;
    ConnectionConfig config() const;
    ConnectionReport report() const;
private:
    void log(const std::string& text);
    mutable std::mutex mutex_;
    ConnectionConfig config_;
    ConnectionReport report_;
    State state_;
    std::vector<WifiNetwork> networks_;
    std::deque<ConnectionJob> jobs_;
    std::shared_ptr<std::atomic<bool>> activeWifiJob_;
    std::deque<std::string> logs_;
    std::optional<double> setpoint_;
    std::string code_,session_,address_,name_,verified_;
    bool active_=false,simulated_=false,savePending_=false,persisted_=true;
    uint32_t revision_=0,openedAt_=0,now_=0,lastLogin_=0;
    unsigned failedLogins_=0;
    uint32_t scanGeneration_=0;
};
uint32_t connectionMillis();
std::string randomCode(size_t count);
}
