#include "Esp32WifiService.h"
#ifdef ARDUINO_ARCH_ESP32
#include <WiFi.h>
#include <esp_wifi.h>
#include <algorithm>
namespace thermostat {
void Esp32WifiService::scan(uint32_t now){
    WiFi.mode(WIFI_STA);networks_.clear();started_=now;status_=WifiStatus::Scanning;
    WiFi.scanDelete();
    int result=WiFi.scanNetworks(true);
    if(result==WIFI_SCAN_FAILED)status_=WifiStatus::Failed;
}
void Esp32WifiService::connect(const WifiNetwork& network,const std::string& password,uint32_t now){
    // No application password file or log. Persistence policy is deferred to the firmware.
    WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);
    WiFi.begin(network.ssid.c_str(),network.secured?password.c_str():nullptr);
    status_=WifiStatus::Connecting;started_=now;
}
void Esp32WifiService::cancel(){
    if(status_==WifiStatus::Scanning){esp_wifi_scan_stop();WiFi.scanDelete();}
    if(status_==WifiStatus::Connecting){WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);}
    status_=WiFi.status()==WL_CONNECTED?WifiStatus::Connected:WifiStatus::Idle;
}
void Esp32WifiService::tick(uint32_t now){
    if(status_==WifiStatus::Scanning){
        int count=WiFi.scanComplete();
        if(count>=0){
            for(int i=0;i<count && networks_.size()<20;i++){
                std::string ssid=WiFi.SSID(i).c_str();if(ssid.empty())continue;
                // Deduplicate visible SSIDs; use strongest AP (scan defaults to RSSI order).
                auto found=std::find_if(networks_.begin(),networks_.end(),[&](const WifiNetwork& n){return n.ssid==ssid;});
                if(found==networks_.end())networks_.push_back({ssid,WiFi.RSSI(i),WiFi.encryptionType(i)!=WIFI_AUTH_OPEN});
            }
            WiFi.scanDelete();status_=WifiStatus::Ready;
        }else if(count==WIFI_SCAN_FAILED || uint32_t(now-started_)>15000){esp_wifi_scan_stop();WiFi.scanDelete();status_=WifiStatus::Failed;}
    }else if(status_==WifiStatus::Connecting){
        if(WiFi.status()==WL_CONNECTED)status_=WifiStatus::Connected;
        else if(uint32_t(now-started_)>20000){WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);status_=WifiStatus::Failed;}
    }else if(status_==WifiStatus::Connected && WiFi.status()!=WL_CONNECTED)status_=WifiStatus::Idle;
}
std::string Esp32WifiService::connectedSsid() const{return WiFi.status()==WL_CONNECTED?WiFi.SSID().c_str():"";}
}
#endif
