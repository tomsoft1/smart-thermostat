#pragma once
#include "Thermostat.h"
#include "matter/MatterBridge.h"
#include "WifiSetup.h"
#include "ConnectionPortal.h"
#include "weather/Weather.h"
#include <ArduinoJson.h>
#include <deque>
#include <memory>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
namespace thermostat {
struct ConnectionConfig {
    std::string wifiSsid,wifiPassword,hostname="thermostat";
    bool wifiOpen=false;
    std::string shellyHost,shellyPassword;
    int shellyPort=80,relayId=0,watchdogId=-1;
    bool inverted=true,shellyEnabled=false,simulateShelly=true;
    std::string mqttHost,mqttUser,mqttPassword,mqttCa,deviceId="thermostat-sim",mqttTopicPrefix;
    int mqttPort=8883;
    bool mqttEnabled=false,mqttTls=true;
    WeatherConfig weather;
};
std::string mqttTopicBase(const ConnectionConfig&);
bool mqttTelemetryOnly(const ConnectionConfig&);

std::string configJson(const ConnectionConfig&,bool secrets=false);
bool mergeConfig(const ConnectionConfig&,const std::string&,ConnectionConfig&,std::string& error);
std::string watchdogCode(const ConnectionConfig&);
std::string watchdogMarker(const ConnectionConfig&);
std::string relayFingerprint(const ConnectionConfig&);
struct ConnectionReport {
    std::string wifi="idle",wifiDetail="Non connecte",ssid,ip,hostname;
    std::string shelly="idle",shellyDetail="Non configure",device;
    std::string mqtt="idle",mqttDetail="Desactive";
    bool watchdogReady=false,shellyOnline=false,mqttOnline=false;
    std::optional<bool> actualRelay;
    WeatherSnapshot weather;
    MatterReport matter;
};
std::string mqttTelemetryJson(const State&,const ConnectionReport&);
void mqttWeatherJson(JsonObject,const WeatherSnapshot&);
std::string mqttEventsJson(bool,bool,const std::string&,const State&,const ConnectionReport&,bool flat=false);
struct ConnectionJob {std::string kind;ConnectionConfig config;uint32_t revision;std::shared_ptr<std::atomic<bool>> cancelled=std::make_shared<std::atomic<bool>>(false);uint32_t id=0;};
struct JobResult {bool ok=false;std::string detail;std::vector<WifiNetwork> networks;int watchdogId=-1;std::vector<WeatherLocation> locations{};};
struct ConnectionOperation {uint32_t id;std::string kind,state,detail;size_t count=0;};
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
    virtual std::optional<OperatingMode> takeMode(){return {};}
    virtual std::optional<bool> takeHeatingEnabled(){return {};}
    virtual std::optional<MatterWifi> takeProvisionedWifi(){return {};}
};
class ConnectionManager final : public ConnectionPortal {
public:
    ConnectionManager(ConnectionConfig initial,bool simulated,std::string address,std::string name);
    void open() override;void close() override;
    bool active() const override;
    std::string address() const override;
    std::string accessCode() const override;
    std::string networkName() const override;
    std::string networkPassword() const override;
    uint32_t remainingSeconds() const override;
    ApiResponse api(const std::string& method,const std::string& path,const std::string& body,const std::string& bearer);
    void process(ConnectionBackend&,ConfigStore&); // network worker only, never LVGL task
    void publishState(const State&);
    std::optional<double> takeSetpoint();
    std::optional<bool> takeHeatingEnabled();
    std::optional<OperatingMode> takeMode();
    void cancelWifi();
    bool requestWifiScan();
    bool requestWifiConnection(const WifiNetwork&,const std::string&);
    std::vector<WifiNetwork> wifiNetworks() const;
    uint32_t scanGeneration() const;
    bool wifiScanFailed() const;
    ConnectionConfig config() const;
    ConnectionReport report() const;
private:
    void log(const std::string& text);
    uint32_t queueOperation(const std::string& kind,const ConnectionConfig& config); // mutex held
    void finishOperation(const ConnectionJob& job,bool ok,const std::string& detail,size_t count=0); // mutex held
    mutable std::mutex mutex_;
    ConnectionConfig config_;
    ConnectionReport report_;
    State state_;
    std::vector<WifiNetwork> networks_;
    std::deque<ConnectionJob> jobs_;
    std::deque<ConnectionOperation> operations_;
    uint32_t operationId_=0;
    std::shared_ptr<std::atomic<bool>> activeWifiJob_;
    std::deque<std::string> logs_;
    std::optional<double> setpoint_;
    std::optional<bool> heatingEnabled_;
    std::optional<OperatingMode> mode_;
    std::string code_,session_,address_,name_,verified_;
    bool active_=false,simulated_=false,savePending_=false,persisted_=true,saveRetry_=false;
    uint32_t saveRetryAt_=0;
    uint32_t revision_=0,openedAt_=0,now_=0,lastLogin_=0;
    unsigned failedLogins_=0;
    uint32_t scanGeneration_=0;
    std::vector<WeatherLocation> weatherLocations_;
    std::string weatherSearchState_="idle",weatherSearchDetail_;
    std::string scanState_="idle",scanDetail_="Recherche non lancee";
};
uint32_t connectionMillis();
std::string randomCode(size_t count,bool decimal=false);
}
