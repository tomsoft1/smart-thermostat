#pragma once
#include "ConnectionPortal.h"
#include <cstdint>
#include <string>
#include <vector>
namespace thermostat {
struct WifiNetwork {std::string ssid; int rssi; bool secured;};
enum class WifiStatus {Idle, Scanning, Ready, Connecting, Connected, Failed};
class WifiService {
public:
    virtual ~WifiService()=default;
    virtual void scan(uint32_t now)=0;
    virtual void connect(const WifiNetwork& network, const std::string& password, uint32_t now)=0;
    virtual void cancel()=0;
    virtual void tick(uint32_t now)=0;
    virtual WifiStatus status() const=0;
    virtual const std::vector<WifiNetwork>& networks() const=0;
    virtual std::string connectedSsid() const=0;
    virtual bool simulated() const=0;
};
// Encoder-driven flow shared by LVGL desktop and ESP32. Password never logged.
class WifiSetup {
public:
    enum class Page {Home, Settings, Scanning, Networks, Password, Connecting, Result, Portal};
    explicit WifiSetup(WifiService& service,ConnectionPortal* portal=nullptr):service_(service),portal_(portal){}
    bool rotate(int steps); // false only on Home: caller adjusts the thermostat
    void press();
    void tick(uint32_t now);
    Page page() const{return page_;}
    WifiStatus status() const{return service_.status();}
    bool simulated() const{return service_.simulated();}
    std::string connectedSsid() const{return service_.connectedSsid();}
    std::string title() const;
    std::string body() const;
    std::string choice() const;
    std::string help() const;
    int selection() const{return selected_;}
    size_t passwordLength() const{return password_.size();}
    std::string passwordText() const{return password_;}
    std::string wheelToken(int offset) const;
    static constexpr int characterCount=95; // all printable ASCII, including space
private:
    void clearPassword();
    void startConnection();
    int count() const;
    WifiService& service_;
    ConnectionPortal* portal_;
    Page page_=Page::Home;
    int selected_=0;
    uint32_t now_=0, started_=0;
    WifiNetwork network_{};
    std::string password_,notice_;
};
}
