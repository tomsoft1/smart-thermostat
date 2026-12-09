#include "connection/Connection.h"
#include <algorithm>
#include <cmath>
#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#include <esp_system.h>
#else
#include <chrono>
#include <random>
#endif
namespace thermostat {
uint32_t connectionMillis(){
#ifdef ARDUINO_ARCH_ESP32
 return millis();
#else
 static auto start=std::chrono::steady_clock::now();return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count());
#endif
}
std::string randomCode(size_t count,bool decimal){
    static const char alphabet[]="23456789ABCDEFGHJKLMNPQRSTUVWXYZ";std::string code;
#ifndef ARDUINO_ARCH_ESP32
    std::random_device random;
#endif
    while(code.size()<count){
#ifdef ARDUINO_ARCH_ESP32
        uint32_t n=esp_random();
#else
        uint32_t n=random();
#endif
        code+=decimal?"0123456789"[n%10]:alphabet[n%32];
    }return code;
}
std::optional<OperatingMode> ConnectionManager::takeMode(){std::lock_guard<std::mutex> lock(mutex_);auto value=mode_;mode_.reset();return value;}
std::optional<bool> ConnectionManager::takeHeatingEnabled(){std::lock_guard<std::mutex> lock(mutex_);auto value=heatingEnabled_;heatingEnabled_.reset();return value;}
ConnectionManager::ConnectionManager(ConnectionConfig initial,bool simulated,std::string address,std::string name):config_(std::move(initial)),address_(std::move(address)),name_(std::move(name)),simulated_(simulated){if(config_.weather.enabled){report_.weather.city=config_.weather.location.name;report_.weather.state="waiting";report_.weather.detail="Meteo en attente de connexion";}}
void ConnectionManager::log(const std::string& text){logs_.push_front(text);if(logs_.size()>40)logs_.pop_back();}
uint32_t ConnectionManager::queueOperation(const std::string& kind,const ConnectionConfig& config){
 ConnectionJob job{kind,config,revision_};job.id=++operationId_;jobs_.push_back(job);
 operations_.push_front({job.id,kind,"pending","Operation en attente",0});if(operations_.size()>8)operations_.pop_back();return job.id;
}
void ConnectionManager::finishOperation(const ConnectionJob& job,bool ok,const std::string& detail,size_t count){
 for(auto& operation:operations_)if(operation.id==job.id){operation.state=ok?"success":"error";operation.detail=detail;operation.count=count;return;}
}
void ConnectionManager::open(){std::lock_guard<std::mutex> lock(mutex_);if(active_)return;active_=true;code_=randomCode(4,true);session_.clear();openedAt_=connectionMillis();failedLogins_=0;log("Mode Connexion ouvert (10 minutes)");}
void ConnectionManager::close(){std::lock_guard<std::mutex> lock(mutex_);active_=false;session_.clear();code_.clear();log("Mode Connexion ferme");}
bool ConnectionManager::active() const{std::lock_guard<std::mutex> lock(mutex_);return active_;}
std::string ConnectionManager::address() const{return address_;}
std::string ConnectionManager::networkName() const{return name_;}
std::string ConnectionManager::networkPassword() const{std::lock_guard<std::mutex> lock(mutex_);return {};}
uint32_t ConnectionManager::remainingSeconds() const{
    std::lock_guard<std::mutex> lock(mutex_);
    if(!active_)return 0;
    const uint32_t elapsed=connectionMillis()-openedAt_;
    return elapsed>=600000?0:(600000-elapsed)/1000;
}
std::string ConnectionManager::accessCode() const{std::lock_guard<std::mutex> lock(mutex_);return code_;}
void ConnectionManager::cancelWifi(){
 std::lock_guard<std::mutex> lock(mutex_);if(activeWifiJob_)activeWifiJob_->store(true);
 for(auto& job:jobs_)if(job.kind.rfind("wifi_",0)==0)job.cancelled->store(true);
}
bool ConnectionManager::requestWifiScan(){
 std::lock_guard<std::mutex> lock(mutex_);if(jobs_.size()>=4||scanState_=="pending")return false;
 jobs_.push_back({"wifi_scan",config_,revision_});scanState_="pending";scanDetail_="Recherche en cours";report_.wifi="pending";return true;
}
bool ConnectionManager::requestWifiConnection(const WifiNetwork& network,const std::string& password){
 std::lock_guard<std::mutex> lock(mutex_);if(jobs_.size()>=4)return false;
 JsonDocument patch;patch["wifi"]["ssid"]=network.ssid;patch["wifi"]["password"]=password;patch["wifi"]["open"]=!network.secured;
 std::string body,error;serializeJson(patch,body);ConnectionConfig next;if(!mergeConfig(config_,body,next,error))return false;
 config_=next;revision_++;savePending_=true;persisted_=false;jobs_.push_back({"wifi_connect",config_,revision_});report_.wifi="pending";return true;
}
std::vector<WifiNetwork> ConnectionManager::wifiNetworks() const{std::lock_guard<std::mutex> lock(mutex_);return networks_;}
uint32_t ConnectionManager::scanGeneration() const{std::lock_guard<std::mutex> lock(mutex_);return scanGeneration_;}
bool ConnectionManager::wifiScanFailed() const{std::lock_guard<std::mutex> lock(mutex_);return scanState_=="error";}
ConnectionConfig ConnectionManager::config() const{std::lock_guard<std::mutex> lock(mutex_);return config_;}
ConnectionReport ConnectionManager::report() const{std::lock_guard<std::mutex> lock(mutex_);return report_;}
void ConnectionManager::publishState(const State& s){std::lock_guard<std::mutex> lock(mutex_);state_=s;}
std::optional<double> ConnectionManager::takeSetpoint(){std::lock_guard<std::mutex> lock(mutex_);auto value=setpoint_;setpoint_.reset();return value;}
ApiResponse ConnectionManager::api(const std::string& method,const std::string& path,const std::string& body,const std::string& bearer){
    std::lock_guard<std::mutex> lock(mutex_);now_=connectionMillis();JsonDocument out;
    auto response=[&](int code){std::string text;serializeJson(out,text);return ApiResponse{code,text};};
    auto error=[&](int code,const char* message){out["error"]=message;return response(code);};
    if(body.size()>12000)return error(413,"Requete trop volumineuse");
    if(method=="GET" && path=="/api/public"){out["simulated"]=simulated_;out["connection_mode"]=active_;out["name"]=name_;return response(200);}
    if(!active_ || uint32_t(now_-openedAt_)>=600000){active_=false;session_.clear();return error(423,"Ouvrir le mode Connexion sur le thermostat");}
    JsonDocument input;if(!body.empty() && (deserializeJson(input,body)||!input.is<JsonObject>()))return error(400,"Objet JSON invalide");
    if(method=="POST" && path=="/api/login"){
        if(failedLogins_>=5 && uint32_t(now_-lastLogin_)<30000)return error(429,"Attendre 30 secondes avant de reessayer");
        lastLogin_=now_;
        if(!input["code"].is<const char*>() || input["code"].as<std::string>()!=code_){failedLogins_++;return error(401,"Code incorrect");}
        failedLogins_=0;session_=randomCode(48);out["token"]=session_;return response(200);
    }
    if(session_.empty()||bearer!=session_)return error(401,"Authentification requise");
    if(method=="GET" && path.rfind("/api/operations/",0)==0){
        const auto id=path.substr(16);
        for(const auto& operation:operations_)if(std::to_string(operation.id)==id){out["id"]=operation.id;out["kind"]=operation.kind;out["state"]=operation.state;out["detail"]=operation.detail;out["count"]=operation.count;return response(200);}
        return error(404,"Resultat indisponible, relancer l'operation");
    }
    if(method=="GET"&&path=="/api/matter/pairing"){
        if(!report_.matter.supported)return error(404,"Matter non inclus");
        if(!report_.matter.windowOpen)return error(409,"Ouvrir la fenetre d'appairage Matter");
        out["manual_code"]=report_.matter.manualCode;out["qr_payload"]=report_.matter.qrPayload;return response(200);
    }
    if(method=="POST"&&(path=="/api/matter/open"||path=="/api/matter/close")){
        if(!report_.matter.supported)return error(404,"Matter non inclus");
        if(!report_.matter.started)return error(409,"Matter attend le Wi-Fi ou a echoue");
        out["operation_id"]=queueOperation(path=="/api/matter/open"?"matter_open":"matter_close",config_);return response(202);
    }
    if(method=="GET" && path=="/api/config")return {200,configJson(config_)};
    if(method=="PUT" && path=="/api/config"){
        ConnectionConfig next;std::string reason;if(!mergeConfig(config_,body,next,reason))return error(422,reason.c_str());
        if(!simulated_ && next.simulateShelly)return error(422,"Simulation Shelly indisponible sur ESP32");
        const bool changed=relayFingerprint(next)!=relayFingerprint(config_)||next.shellyPassword!=config_.shellyPassword;
        if(changed){next.shellyEnabled=false;verified_.clear();report_.watchdogReady=false;report_.actualRelay.reset();}
        if(next.shellyEnabled && !config_.shellyEnabled && (verified_!=relayFingerprint(next)||!report_.shellyOnline))return error(409,"Tester le Shelly avant activation");
        if(!(next.weather==config_.weather)){report_.weather={};if(next.weather.enabled){report_.weather.city=next.weather.location.name;report_.weather.state="waiting";report_.weather.detail="Meteo en attente de mise a jour";}}
        config_=std::move(next);revision_++;savePending_=true;persisted_=false;log("Configuration mise a jour");out["saved"]=false;out["queued"]=true;out["config"]=serialized(configJson(config_));return response(202);
    }
    if(method=="GET" && path=="/api/status"){
        out["configuration_saved"]=persisted_;out["simulated"]=simulated_;out["connection_mode"]=active_;out["remaining_seconds"]=(600000-uint32_t(now_-openedAt_))/1000;
        out["heating_enabled"]=state_.enabled;out["matter"]["supported"]=report_.matter.supported;out["matter"]["started"]=report_.matter.started;out["matter"]["commissioned"]=report_.matter.commissioned;out["matter"]["window_open"]=report_.matter.windowOpen;out["matter"]["detail"]=report_.matter.detail;out["matter"]["free_internal"]=report_.matter.freeInternal;out["matter"]["largest_internal"]=report_.matter.largestInternal;
        out["mode"]=modeName(state_.mode);out["setpoint"]=state_.setpoint;out["heating_requested"]=state_.heatingRequested;out["sensor_online"]=state_.sensorOnline;out["manual_heating"]=state_.manualHeating;
        if(state_.sensorOnline && state_.measurement){out["temperature"]=state_.measurement->temperature;out["humidity"]=state_.measurement->humidity;}
        out["wifi"]["state"]=report_.wifi;out["wifi"]["detail"]=report_.wifiDetail;out["wifi"]["ssid"]=report_.ssid;out["wifi"]["ip"]=report_.ip;out["wifi"]["hostname"]=report_.hostname;
        out["shelly"]["state"]=report_.shelly;out["shelly"]["detail"]=report_.shellyDetail;out["shelly"]["online"]=report_.shellyOnline;out["shelly"]["device"]=report_.device;out["shelly"]["watchdog"]=report_.watchdogReady;out["shelly"]["enabled"]=config_.shellyEnabled;
        if(report_.actualRelay)out["shelly"]["relay_on"]=*report_.actualRelay;
        auto weather=out["weather"].to<JsonObject>();const auto& forecast=report_.weather;
        weather["enabled"]=config_.weather.enabled;weather["state"]=forecast.state;weather["detail"]=forecast.detail;weather["city"]=forecast.city;weather["available"]=forecast.available;weather["stale"]=forecast.stale;weather["updated_at"]=forecast.updatedAt;
        if(forecast.available){weather["temperature"]=forecast.temperature;weather["description"]=weatherDescription(forecast.code);weather["observed_at"]=forecast.observedAt;}
        out["mqtt"]["state"]=report_.mqtt;out["mqtt"]["detail"]=report_.mqttDetail;out["mqtt"]["online"]=report_.mqttOnline;return response(200);
    }
    if(method=="GET" && path=="/api/wifi/networks"){
        out["state"]=scanState_;out["detail"]=scanDetail_;out["generation"]=scanGeneration_;auto list=out["networks"].to<JsonArray>();for(const auto& n:networks_){auto item=list.add<JsonObject>();item["ssid"]=n.ssid;item["rssi"]=n.rssi;item["secured"]=n.secured;}return response(200);
    }
    if(method=="GET" && path=="/api/weather/locations"){
        out["state"]=weatherSearchState_;out["detail"]=weatherSearchDetail_;auto list=out["locations"].to<JsonArray>();
        for(const auto& location:weatherLocations_){auto item=list.add<JsonObject>();item["city"]=location.name;item["region"]=location.region;item["country"]=location.country;item["latitude"]=location.latitude;item["longitude"]=location.longitude;}return response(200);
    }
    if(method=="POST" && path=="/api/weather/search"){
        if(!input["query"].is<const char*>())return error(422,"Saisir une ville");
        auto query=input["query"].as<std::string>();if(query.size()<2||query.size()>80)return error(422,"Ville : 2 a 80 caracteres");
        if(jobs_.size()>=4||weatherSearchState_=="pending")return error(409,"Une recherche est deja en cours");
        auto trial=config_;trial.weather.location.name=query;out["operation_id"]=queueOperation("weather_search",trial);weatherLocations_.clear();weatherSearchState_="pending";weatherSearchDetail_="Recherche de la ville en cours";out["queued"]=true;return response(202);
    }
    if(method=="GET" && path=="/api/logs"){auto logs=out["logs"].to<JsonArray>();for(const auto& line:logs_)logs.add(line);return response(200);}
    if(method=="PUT" && path=="/api/setpoint"){
        if(!input["setpoint"].is<double>())return error(422,"Consigne numerique requise");double value=input["setpoint"].as<double>();Controller validator;
        if(!validator.setSetpoint(value))return error(422,"Consigne : 7 a 28 °C par pas de 0.5 °C");setpoint_=value;out["accepted"]=true;return response(202);
    }
    if(method=="PUT" && path=="/api/heating"){
        if(!input["enabled"].is<bool>())return error(422,"Etat booleen requis");
        heatingEnabled_=input["enabled"].as<bool>();out["accepted"]=true;return response(202);
    }
    if(method=="POST" && path=="/api/connection/close"){active_=false;session_.clear();code_.clear();out["closed"]=true;return response(200);}
    if(method=="POST"){
        std::string kind;
        if(path=="/api/wifi/scan")kind="wifi_scan";else if(path=="/api/wifi/connect")kind="wifi_connect";
        else if(path=="/api/shelly/test")kind="shelly_test";else if(path=="/api/shelly/watchdog")kind="shelly_watchdog";else if(path=="/api/mqtt/test")kind="mqtt_test";
        if(!kind.empty()){
            if(jobs_.size()>=4)return error(429,"Une operation est deja en attente");
            if(kind=="wifi_scan" && scanState_=="pending")return error(409,"Recherche Wi-Fi deja en cours");
            if(kind=="wifi_connect" && config_.wifiSsid.empty())return error(422,"Selectionner un reseau Wi-Fi");
            if(kind.find("shelly_")==0 && config_.shellyHost.empty())return error(422,"Adresse Shelly manquante");
            if(kind=="mqtt_test"){ConnectionConfig trial=config_;trial.mqttEnabled=true;ConnectionConfig validated;std::string reason;if(!mergeConfig(trial,"{}",validated,reason))return error(422,reason.c_str());}
            out["operation_id"]=queueOperation(kind,config_);
            if(kind=="wifi_scan"){scanState_="pending";scanDetail_="Recherche en cours";}
            if(kind.find("wifi_")==0){report_.wifi="pending";report_.wifiDetail="Operation en cours";}
            if(kind.find("shelly_")==0){report_.shelly="pending";report_.shellyDetail="Operation en cours";}
            if(kind=="mqtt_test"){report_.mqtt="pending";report_.mqttDetail="Operation en cours";}
            out["queued"]=true;return response(202);
        }
    }
    return error(404,"Route inconnue");
}
void ConnectionManager::process(ConnectionBackend& backend,ConfigStore& store){
    ConnectionConfig cfg;State state;std::optional<ConnectionJob> job;bool active,save;uint32_t revision;
    {std::lock_guard<std::mutex> lock(mutex_);now_=connectionMillis();if(active_ && uint32_t(now_-openedAt_)>=600000){active_=false;session_.clear();code_.clear();}
        cfg=config_;state=state_;active=active_;revision=revision_;save=savePending_&&(!saveRetry_||int32_t(now_-saveRetryAt_)>=0);if(save)savePending_=false;
        if(!jobs_.empty()){job=jobs_.front();jobs_.pop_front();if(job->kind.rfind("wifi_",0)==0)activeWifiJob_=job->cancelled;for(auto& operation:operations_)if(operation.id==job->id){operation.state="running";operation.detail="Operation en cours";}}}
    if(job && (job->revision!=revision||job->cancelled->load())){
        if(job->kind=="wifi_scan"){std::lock_guard<std::mutex> lock(mutex_);scanState_="error";scanDetail_="Recherche annulee, relancer";networks_.clear();scanGeneration_++;}
        if(job->kind=="weather_search"){std::lock_guard<std::mutex> lock(mutex_);weatherSearchState_="error";weatherSearchDetail_="Recherche annulee, relancer";}
        {std::lock_guard<std::mutex> lock(mutex_);finishOperation(*job,false,"Operation annulee : configuration modifiee ou demande retiree");}
        job.reset();
    }
    backend.provisioning(active,{});
    if(save){bool ok=store.save(cfg);std::lock_guard<std::mutex> lock(mutex_);if(revision==revision_)persisted_=ok;if(!ok){savePending_=true;saveRetry_=true;saveRetryAt_=now_+3000;log("Erreur de sauvegarde : nouvelle tentative dans 3 secondes");}else saveRetry_=false;}
    if(job){
        auto result=backend.run(*job);
        std::lock_guard<std::mutex> lock(mutex_);
        const bool current=job->revision==revision_&&!job->cancelled->load();
        finishOperation(*job,current&&result.ok,current?result.detail:"Operation annulee : configuration modifiee ou demande retiree",job->kind=="weather_search"?result.locations.size():result.networks.size());
        if(current){
            if(job->kind=="wifi_scan"){networks_=result.ok?result.networks:std::vector<WifiNetwork>{};scanState_=result.ok?"ready":"error";scanDetail_=result.detail;scanGeneration_++;}
            if(job->kind=="weather_search"){weatherLocations_=result.locations;weatherSearchState_=result.ok?"ready":"error";weatherSearchDetail_=result.detail;}
            if(job->kind=="shelly_watchdog" && result.ok && result.watchdogId>=0){config_.watchdogId=result.watchdogId;cfg=config_;savePending_=true;persisted_=false;revision_=++revision;}
            if(job->kind=="shelly_test" || job->kind=="shelly_watchdog"){
                if(result.ok)verified_=relayFingerprint(config_);else verified_.clear();}
            log(result.detail);
        }else if(job->kind=="wifi_scan"){
            networks_.clear();scanState_="error";scanDetail_="Recherche annulee, relancer";scanGeneration_++;
        }else if(job->kind=="weather_search"){weatherSearchState_="error";weatherSearchDetail_="Recherche annulee, relancer";weatherLocations_.clear();}
    }
    auto report=backend.tick(cfg,state);auto incoming=backend.takeMqttSetpoint();auto enabled=backend.takeHeatingEnabled();auto mode=backend.takeMode();auto provisionedWifi=backend.takeProvisionedWifi();
    {std::lock_guard<std::mutex> lock(mutex_);if(revision==revision_){report_=std::move(report);if(!report_.shellyOnline)verified_.clear();}
        if(provisionedWifi){
            JsonDocument patch;patch["wifi"]["ssid"]=provisionedWifi->ssid;patch["wifi"]["password"]=provisionedWifi->password;patch["wifi"]["open"]=provisionedWifi->open;
            std::string body,error;serializeJson(patch,body);ConnectionConfig next;
            if(mergeConfig(config_,body,next,error)){
                if(next.wifiSsid!=config_.wifiSsid||next.wifiPassword!=config_.wifiPassword||next.wifiOpen!=config_.wifiOpen){config_=std::move(next);revision_++;savePending_=true;persisted_=false;verified_.clear();config_.shellyEnabled=false;log("Reseau provisionne par Matter : sauvegarde demandee");}
            }else log("Reseau Matter non enregistre : parametres Wi-Fi invalides");
        }
        if(mode)mode_=mode;
        if(enabled)heatingEnabled_=enabled;
        if(incoming){Controller validator;if(validator.setSetpoint(*incoming))setpoint_=incoming;}}
}
}
