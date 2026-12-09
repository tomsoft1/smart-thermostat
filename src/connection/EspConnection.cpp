#include "connection/MqttCommands.h"
#include "connection/EspConnection.h"
#ifdef THERMOSTAT_MATTER
#include "matter/MatterService.h"
#include <nvs_flash.h>
#endif
#ifdef ARDUINO_ARCH_ESP32
#include "connection/ShellyLink.h"
#include "weather/WeatherRoots.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <mdns.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <PubSubClient.h>
#include <esp_wifi.h>
#include <mbedtls/sha256.h>
#include <mbedtls/version.h>
#include <cstdlib>
#include <algorithm>
#include <ctime>
namespace thermostat {
namespace {
std::string sha256(const std::string& text){unsigned char hash[32];
#if MBEDTLS_VERSION_MAJOR >= 3
 mbedtls_sha256(reinterpret_cast<const unsigned char*>(text.data()),text.size(),hash,0);
#else
 mbedtls_sha256_ret(reinterpret_cast<const unsigned char*>(text.data()),text.size(),hash,0);
#endif
 char hex[65];for(int i=0;i<32;i++)snprintf(hex+i*2,3,"%02x",hash[i]);return hex;}
std::string digestField(const std::string& header,const std::string& key){
 size_t start=header.find(key+"=");if(start==std::string::npos)return {};start+=key.size()+1;
 if(start<header.size()&&header[start]=='"'){size_t end=header.find('"',++start);return header.substr(start,end-start);}
 return header.substr(start,header.find(',',start)-start);
}
class EspRpc final:public RpcTransport {
public:
 bool call(const ConnectionConfig& c,const std::string& method,JsonDocument& params,JsonDocument& result,std::string& error) override{
  if(c.simulateShelly){error="La simulation Shelly est reservee au PC";return false;}
  if(WiFi.status()!=WL_CONNECTED){error="Wi-Fi non connecte";return false;}
  JsonDocument request;request["id"]=1;request["method"]=method;request["params"].set(params.as<JsonVariant>());std::string body;serializeJson(request,body);
  WiFiClient client;HTTPClient http;http.useHTTP10(true);http.setConnectTimeout(1200);http.setTimeout(3000);
  std::string url="http://"+c.shellyHost+":"+std::to_string(c.shellyPort)+"/rpc";
  if(!http.begin(client,url.c_str())){error="Client HTTP indisponible";return false;}
  const char* keys[]={"WWW-Authenticate"};http.collectHeaders(keys,1);http.addHeader("Content-Type","application/json");
  int status=http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(body.data())),body.size());
  if(status==401 && !c.shellyPassword.empty()){
   const std::string challenge=http.header("WWW-Authenticate").c_str();const auto realm=digestField(challenge,"realm"),nonce=digestField(challenge,"nonce"),algorithm=digestField(challenge,"algorithm");
   if(realm.empty()||nonce.empty()||algorithm!="SHA-256"){http.end();error="Challenge digest Shelly SHA-256 invalide";return false;}
   const auto cnonce=randomCode(16);const std::string nc="00000001";
   auto response=sha256(sha256("admin:"+realm+":"+c.shellyPassword)+":"+nonce+":"+nc+":"+cnonce+":auth:"+sha256("POST:/rpc"));
   std::string auth="Digest username=\"admin\", realm=\""+realm+"\", nonce=\""+nonce+"\", uri=\"/rpc\", algorithm=SHA-256, response=\""+response+"\", qop=auth, nc="+nc+", cnonce=\""+cnonce+"\"";
   http.end();if(!http.begin(client,url.c_str())){error="Client HTTP indisponible";return false;}
   http.addHeader("Content-Type","application/json");http.addHeader("Authorization",auth.c_str());status=http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(body.data())),body.size());
  }
  if(status!=200){http.end();error=status==401?"Authentification Shelly refusee":"Erreur HTTP Shelly "+std::to_string(status);return false;}
  if(http.getSize()>16384){http.end();error="Reponse Shelly trop volumineuse";return false;}
  JsonDocument envelope;auto jsonError=deserializeJson(envelope,http.getStream());http.end();
  if(jsonError||!envelope["error"].isNull()||envelope["result"].isUnbound()){error="Reponse RPC Shelly invalide";return false;}
  result.set(envelope["result"]);return true;
 }
};
class EspStore final:public ConfigStore {
public:
 bool save(const ConnectionConfig& c) override{Preferences preferences;if(!preferences.begin("thermostat",false))return false;auto text=configJson(c,true);bool ok=preferences.putBytes("connections",text.data(),text.size())==text.size();if(ok){std::string check(text.size(),char(0));ok=preferences.getBytesLength("connections")==text.size()&&preferences.getBytes("connections",&check[0],check.size())==check.size()&&check==text;}preferences.end();Serial.printf("[storage] configuration save=%s\n",ok?"verified":"failed");return ok;}
};
class EspWeatherHttp final:public WeatherTransport {
public:
 bool get(const std::string& url,std::string& body,std::string& error)override{
  if(WiFi.status()!=WL_CONNECTED){error="Connecter le thermostat a Internet";return false;}
  if(time(nullptr)<1700000000){error="Synchronisation de l'heure en cours, reessayer";return false;}
  WiFiClientSecure client;client.setCACert(weatherRootCa);client.setHandshakeTimeout(4);
  HTTPClient http;http.useHTTP10(true);http.setConnectTimeout(2500);http.setTimeout(3000);
  if(!http.begin(client,url.c_str())){error="Client meteo indisponible";return false;}
  const int status=http.GET(),size=http.getSize();
  if(status!=200||size>16384){http.end();error="Service meteo indisponible (HTTP "+std::to_string(status)+")";return false;}
  body.clear();auto* stream=http.getStreamPtr();uint32_t started=millis();
  while(uint32_t(millis()-started)<4000){
   int available=stream->available();if(available){char data[256];size_t count=stream->readBytes(data,std::min<int>(available,sizeof(data)));if(body.size()+count>16384){http.end();error="Reponse meteo trop volumineuse";return false;}body.append(data,count);}
   if(size>=0&&body.size()>=size)break;
   if(!http.connected()&&!stream->available())break;vTaskDelay(pdMS_TO_TICKS(1));
  }
  http.end();if(body.empty()||(size>=0&&body.size()!=size)){error="Reponse meteo incomplete";return false;}return true;
 }
};
class EspBackend final:public ConnectionBackend {
#ifdef THERMOSTAT_MATTER
 MatterService matter_;bool portalWasActive_=false;
#endif
 EspRpc rpc_;ShellyLink shelly_{rpc_};ConnectionReport report_;
 EspWeatherHttp weatherHttp_;WeatherService weather_{weatherHttp_};
 WiFiClient plain_;WiFiClientSecure secure_;PubSubClient mqtt_{plain_};
 ConnectionConfig mqttConfig_;std::string mqttKey_,base_;MqttCommands commands_;
 std::string mdnsConfigured_;
 bool ap_=false,mdns_=false,bootWifi_=false;uint32_t lastWifiAttempt_=0,lastConnect_=0,lastPublish_=0;
 std::string previousShellyState_,lastShellyLog_;bool previousSensor_=true,previousShelly_=true;
 void connectWifi(const ConnectionConfig& c){
  // Core 3.3.8 only disconnects an already connected STA in begin(). An
  // unfinished attempt must also be cancelled before replacing its config.
  WiFi.setAutoReconnect(false);WiFi.persistent(false);
  if(!WiFi.mode(ap_?WIFI_AP_STA:WIFI_STA)){Serial.println("[wifi] radio mode failed");return;}
  const auto stopped=esp_wifi_disconnect();
  if(stopped!=ESP_OK&&stopped!=ESP_ERR_WIFI_NOT_CONNECT)Serial.printf("[wifi] disconnect pending attempt: %s\n",esp_err_to_name(stopped));
  vTaskDelay(pdMS_TO_TICKS(100));
  Serial.printf("[wifi] starting saved SSID=%s\n",c.wifiSsid.c_str());
  WiFi.begin(c.wifiSsid.c_str(),c.wifiOpen?nullptr:c.wifiPassword.c_str());
  WiFi.setAutoReconnect(true);
 }
 void stopMqtt(){if(mqtt_.connected()&&!mqttTelemetryOnly(mqttConfig_))mqtt_.publish((base_+"/availability").c_str(),"offline",true);mqtt_.disconnect();plain_.stop();secure_.stop();}
 bool publish(const char* suffix,const std::string& payload,bool retained=true){return mqtt_.publish((base_+"/"+suffix).c_str(),payload.c_str(),retained);}
public:
 EspBackend(){mqtt_.setBufferSize(2048);mqtt_.setSocketTimeout(2);mqtt_.setKeepAlive(30);secure_.setTimeout(2000);secure_.setHandshakeTimeout(5);
  mqtt_.setCallback([this](char* topic,uint8_t* payload,unsigned length){
   if(length>512)return;commands_.receive(base_,topic,std::string(reinterpret_cast<char*>(payload),length));
  });
 }
 bool simulated() const override{return false;}
 std::string address() const override{return "http://192.168.4.1";}
 void provisioning(bool active,const std::string&) override{
  if(active==ap_)return;
  if(active){WiFi.mode(WIFI_AP_STA);WiFi.softAPConfig(IPAddress(192,168,4,1),IPAddress(192,168,4,1),IPAddress(255,255,255,0));
   ap_=WiFi.softAP(EspConnectionRuntime::apName().c_str(),nullptr);
   Serial.printf("[wifi] configuration AP=%s name=%s\n",ap_?"ready":"failed",EspConnectionRuntime::apName().c_str());
  }else{WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);ap_=false;}
 }
 JobResult run(const ConnectionJob& j) override{
#ifdef THERMOSTAT_MATTER
  if(j.kind=="matter_open"){bool ok=matter_.openPairing();return {ok,ok?"Fenetre Matter ouverte":"Appairage Matter indisponible",{},-1};}
  if(j.kind=="matter_close"){matter_.closePairing();return {true,"Fenetre Matter fermee",{},-1};}
#endif

  if(j.kind=="weather_search"){JobResult result;result.ok=weather_.search(j.config.weather.location.name,result.locations,result.detail);return result;}
  if(j.kind=="wifi_scan"){
   // An ESP32 station trying to reconnect rejects scans with WIFI_STATE.
   // Stop that attempt, while leaving the configuration AP and HTTP alive.
   const bool reconnect=WiFi.getAutoReconnect(),connected=WiFi.status()==WL_CONNECTED;
   WiFi.setAutoReconnect(false);
   if(!WiFi.mode(ap_?WIFI_AP_STA:WIFI_STA)){WiFi.setAutoReconnect(reconnect);return {false,"Impossible de demarrer la radio Wi-Fi",{},-1};}
   if(!connected){esp_wifi_disconnect();vTaskDelay(pdMS_TO_TICKS(100));}
   WiFi.scanDelete();WiFi.setScanActiveMinTime(30);
   // Short off-channel dwell times keep the phone's AP connection responsive.
   int count=WiFi.scanNetworks(true,false,false,120);uint32_t start=millis();
   while(count==WIFI_SCAN_RUNNING && uint32_t(millis()-start)<12000&&!j.cancelled->load()){vTaskDelay(pdMS_TO_TICKS(20));count=WiFi.scanComplete();}
   JobResult result;result.ok=count>=0&&!j.cancelled->load();
   result.detail=j.cancelled->load()?"Recherche annulee":count==WIFI_SCAN_RUNNING?"Recherche expiree, reessayer":count<0?"La radio refuse la recherche Wi-Fi, reessayer":count==0?"Aucun reseau 2,4 GHz trouve":"Recherche Wi-Fi terminee";
   for(int i=0;i<count&&result.networks.size()<20;i++){std::string ssid=WiFi.SSID(i).c_str();if(ssid.empty()||ssid==EspConnectionRuntime::apName())continue;bool found=false;for(const auto& n:result.networks)if(n.ssid==ssid)found=true;
    if(!found)result.networks.push_back({ssid,WiFi.RSSI(i),WiFi.encryptionType(i)!=WIFI_AUTH_OPEN});}
   std::sort(result.networks.begin(),result.networks.end(),[](const WifiNetwork& a,const WifiNetwork& b){return a.rssi>b.rssi;});
   if(count<0)esp_wifi_scan_stop();WiFi.scanDelete();WiFi.setAutoReconnect(reconnect);
   if(reconnect&&!connected&&!j.config.wifiSsid.empty())WiFi.reconnect();
   Serial.printf("[wifi] scan=%s count=%u elapsed=%lums ap=%s clients=%u code=%d\n",result.ok?"ready":"error",unsigned(result.networks.size()),static_cast<unsigned long>(millis()-start),ap_?"on":"off",WiFi.softAPgetStationNum(),count);
   report_.wifi=result.ok?"ready":"error";report_.wifiDetail=result.detail;return result;
  }
  if(j.kind=="wifi_connect"){
   lastWifiAttempt_=millis();connectWifi(j.config);
   uint32_t start=millis();while((WiFi.status()!=WL_CONNECTED||WiFi.SSID()!=j.config.wifiSsid.c_str())&&uint32_t(millis()-start)<20000&&!j.cancelled->load())vTaskDelay(pdMS_TO_TICKS(20));
   if(j.cancelled->load()){WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);}
   bool ok=WiFi.status()==WL_CONNECTED&&WiFi.SSID()==j.config.wifiSsid.c_str();report_.wifiDetail=ok?"Connecte au reseau local":"Echec Wi-Fi : verifier SSID et mot de passe";report_.wifi=ok?"connected":"error";bootWifi_=true;return {ok,report_.wifiDetail,{},-1};
  }
  if(j.kind=="shelly_test")return shelly_.test(j.config);
  if(j.kind=="shelly_watchdog")return shelly_.install(j.config);
  if(j.kind=="mqtt_test"){
   ConnectionConfig test=j.config;test.mqttEnabled=true;lastConnect_=millis()-5000;State state;tick(test,state);
   bool ok=mqtt_.connected();report_.mqttDetail=ok?"Broker MQTT joignable":report_.mqttDetail;return {ok,report_.mqttDetail,{},-1};
  }
  return {false,"Operation inconnue",{},-1};
 }
 ConnectionReport tick(const ConnectionConfig& c,const State& state) override{
  uint32_t now=millis();bool retryAllowed=true;
#ifdef THERMOSTAT_MATTER
  retryAllowed=!matter_.report().windowOpen;
#endif
  if(retryAllowed&&!c.wifiSsid.empty()&&WiFi.status()!=WL_CONNECTED&&(!bootWifi_||uint32_t(now-lastWifiAttempt_)>=30000)){
   bootWifi_=true;lastWifiAttempt_=now;report_.wifi="connecting";report_.wifiDetail="Reconnexion au reseau enregistre";Serial.printf("[wifi] connecting to saved network; previous_status=%d\n",int(WiFi.status()));connectWifi(c);
  }
  if(WiFi.status()==WL_CONNECTED){lastWifiAttempt_=now;if(report_.wifi!="connected")Serial.println("[wifi] connected to saved network");report_.wifi="connected";report_.ssid=WiFi.SSID().c_str();report_.ip=WiFi.localIP().toString().c_str();report_.wifiDetail="Connecte au reseau local";
   #ifndef THERMOSTAT_MATTER
   if(mdns_&&mdnsConfigured_!=c.hostname){MDNS.end();mdns_=false;}
#endif
   if(!mdns_){
    mdns_=MDNS.begin(c.hostname.c_str());
    if(mdns_){mdnsConfigured_=c.hostname;MDNS.addService("http","tcp",80);MDNS.setInstanceName(("Thermostat "+c.deviceId).c_str());}
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3","pool.ntp.org","time.nist.gov");
   }
   report_.hostname.clear();
   if(mdns_){
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    char actual[MDNS_NAME_BUF_LEN]={0};if(mdns_hostname_get(actual)==ESP_OK)report_.hostname=actual;
#else
    report_.hostname=c.hostname;
#endif
   }
  }else{report_.ssid.clear();report_.ip.clear();report_.hostname.clear();if(report_.wifi=="connected"){report_.wifi="error";report_.wifiDetail="Connexion Wi-Fi perdue";}}
#ifdef THERMOSTAT_MATTER
  matter_.tick(state,WiFi.status()==WL_CONNECTED);report_.matter=matter_.report();
  // CHIP's DNS-SD initialization replaces the shared hostname with the MAC.
  // Keep the configured HTTP name without destroying Matter's mDNS services.
  if(mdns_){char actual[MDNS_NAME_BUF_LEN]={0};if(mdns_hostname_get(actual)==ESP_OK&&c.hostname!=actual&&mdns_hostname_set(c.hostname.c_str())==ESP_OK){report_.hostname=c.hostname;Serial.printf("[network] local hostname restored: %s.local\n",c.hostname.c_str());}}
  if(portalWasActive_&&!ap_)matter_.closePairing();portalWasActive_=ap_;
#endif
  shelly_.tick(c,state,report_,now);
  {
   char logBuf[160];
   std::snprintf(logBuf,sizeof(logBuf),"%s|%d|%d|%d|%d",report_.shelly.c_str(),report_.shellyOnline?1:0,c.shellyEnabled?1:0,report_.watchdogReady?1:0,report_.actualRelay?(*report_.actualRelay?1:0):-1);
   if(lastShellyLog_!=logBuf){
    lastShellyLog_=logBuf;
    Serial.printf("[shelly] state=%s online=%d enabled=%d watchdog=%d relay=%d detail=%s\n",report_.shelly.c_str(),report_.shellyOnline?1:0,c.shellyEnabled?1:0,report_.watchdogReady?1:0,report_.actualRelay?(*report_.actualRelay?1:0):-1,report_.shellyDetail.c_str());
   }
  }
  report_.weather=weather_.tick(c.weather,WiFi.status()==WL_CONNECTED,time(nullptr),now);
  JsonDocument key;key["host"]=c.mqttHost;key["port"]=c.mqttPort;key["user"]=c.mqttUser;key["password"]=c.mqttPassword;key["tls"]=c.mqttTls;key["ca"]=c.mqttCa;key["id"]=c.deviceId;key["topic_prefix"]=mqttTopicBase(c);std::string serialized;serializeJson(key,serialized);
  if(serialized!=mqttKey_){stopMqtt();mqttConfig_=c;mqttKey_=serialized;base_=mqttTopicBase(c);lastConnect_=now-5000;
   if(c.mqttTls){secure_.setCACert(mqttConfig_.mqttCa.c_str());mqtt_.setClient(secure_);}else mqtt_.setClient(plain_);mqtt_.setServer(mqttConfig_.mqttHost.c_str(),c.mqttPort);
  }
  if(!c.mqttEnabled){if(mqtt_.connected())stopMqtt();report_.mqtt="idle";report_.mqttDetail="Desactive";}
  else if(WiFi.status()!=WL_CONNECTED){report_.mqtt="error";report_.mqttDetail="Wi-Fi non connecte";}
  else if(c.mqttTls && (c.mqttCa.empty() || time(nullptr)<1700000000)){report_.mqtt="error";report_.mqttDetail="TLS : certificat CA et heure NTP requis";}
  else{
   if(!mqtt_.connected()&&uint32_t(now-lastConnect_)>=5000){lastConnect_=now;
    const bool connected=mqttTelemetryOnly(c)
     ?mqtt_.connect(c.deviceId.c_str(),c.mqttUser.empty()?nullptr:c.mqttUser.c_str(),c.mqttPassword.c_str())
     :mqtt_.connect(c.deviceId.c_str(),c.mqttUser.empty()?nullptr:c.mqttUser.c_str(),c.mqttPassword.c_str(),(base_+"/availability").c_str(),1,true,"offline");
    if(connected){
     mqtt_.subscribe((base_+"/commands").c_str(),1);
     if(!mqttTelemetryOnly(c))mqtt_.subscribe((base_+"/mode/set").c_str(),1);
     if(!mqttTelemetryOnly(c)){mqtt_.publish((base_+"/availability").c_str(),"online",true);mqtt_.subscribe((base_+"/setpoint/set").c_str(),1);}
    }
   }
   mqtt_.loop();report_.mqtt=mqtt_.connected()?"connected":"error";if(mqtt_.connected())report_.mqttDetail=mqttTelemetryOnly(c)?"Connecte : publication JSON /telemetry":"Publie et recoit les consignes";
   else switch(mqtt_.state()){
    case 1:report_.mqttDetail="MQTT : version de protocole refusee";break;
    case 2:report_.mqttDetail="MQTT : identifiant client refuse";break;
    case 3:report_.mqttDetail="MQTT : serveur indisponible";break;
    case 4:report_.mqttDetail="MQTT : utilisateur ou mot de passe refuse";break;
    case 5:report_.mqttDetail="MQTT : acces non autorise (compte ou topic)";break;
    case -4:report_.mqttDetail="MQTT : delai de reponse depasse";break;
    case -2:report_.mqttDetail=c.mqttTls?"Connexion TCP/TLS impossible : verifier port, CA et TLS":"Connexion TCP impossible : verifier hote et port";break;
    default:report_.mqttDetail="MQTT : connexion perdue ou en attente";break;
   }
   if(mqtt_.connected()&&uint32_t(now-lastPublish_)>=5000){lastPublish_=now;
    auto event=mqttEventsJson(previousSensor_,previousShelly_,previousShellyState_,state,report_,mqttTelemetryOnly(c));
    if(!event.empty())publish(mqttTelemetryOnly(c)?"telemetry":"events",event,false);
    previousSensor_=state.sensorOnline;previousShelly_=report_.shellyOnline;previousShellyState_=report_.shelly;
    auto telemetry=mqttTelemetryJson(state,report_);if(!telemetry.empty()){bool sent=publish("telemetry",telemetry,false);if(mqttTelemetryOnly(c))Serial.printf("[mqtt] telemetry=%s bytes=%u\n",sent?"sent":"failed",unsigned(telemetry.size()));}
    if(!mqttTelemetryOnly(c)){
    JsonDocument status;if(report_.weather.available&&!report_.weather.stale)mqttWeatherJson(status["weather"].to<JsonObject>(),report_.weather);status["setpoint"]=state.setpoint;status["heating_requested"]=state.heatingRequested;
    publish("setpoint/state",std::to_string(state.setpoint));publish("heating/state",state.heatingRequested?"ON":"OFF");publish("shelly/availability",report_.shellyOnline?"online":"offline");
    if(state.sensorOnline&&state.measurement){status["temperature"]=state.measurement->temperature;status["humidity"]=state.measurement->humidity;publish("temperature",std::to_string(state.measurement->temperature));publish("humidity",std::to_string(state.measurement->humidity));}
    if(report_.actualRelay){status["relay_on"]=*report_.actualRelay;publish("relay/state",*report_.actualRelay?"ON":"OFF");}
    std::string payload;serializeJson(status,payload);publish("status",payload);

    }
   }
  }
  report_.mqttOnline=mqtt_.connected();return report_;
 }
 std::optional<MatterWifi> takeProvisionedWifi() override{
#ifdef THERMOSTAT_MATTER
  return matter_.takeWifi();
#else
  return {};
#endif
 }
 std::optional<bool> takeHeatingEnabled() override{
#ifdef THERMOSTAT_MATTER
  return matter_.takeEnabled();
#else
  return {};
#endif
 }
 std::optional<double> takeMqttSetpoint() override{
#ifdef THERMOSTAT_MATTER
  if(auto value=matter_.takeSetpoint())return value;
#endif
  return commands_.takeSetpoint();}
 std::optional<OperatingMode> takeMode() override{return commands_.takeMode();}
};
}
struct EspConnectionRuntime::Impl {
 ConnectionManager& manager;EspBackend backend;EspStore store;WebServer server{80};DNSServer dns;
 std::atomic<bool> running{false},httpDone{true},ioDone{true};
 explicit Impl(ConnectionManager& value):manager(value){}
 void api(){
  Serial.printf("[http] API %s\n",server.uri().c_str());
  if(server.method()!=HTTP_GET&&server.method()!=HTTP_PUT&&server.method()!=HTTP_POST){server.send(405,"application/json","{\"error\":\"Methode non autorisee\"}");return;}
  auto token=server.header("Authorization");if(token.startsWith("Bearer "))token=token.substring(7);else token="";
  auto result=manager.api(server.method()==HTTP_GET?"GET":server.method()==HTTP_PUT?"PUT":"POST",server.uri().c_str(),server.arg("plain").c_str(),token.c_str());
#ifdef THERMOSTAT_MATTER
  if(server.uri()=="/api/matter/pairing"&&result.status==200){JsonDocument d;if(!deserializeJson(d,result.body)){d["qr_svg"]=matterQrSvg(d["qr_payload"]|"");result.body.clear();serializeJson(d,result.body);}}
#endif
  server.sendHeader("Cache-Control","no-store");server.sendHeader("X-Content-Type-Options","nosniff");server.send(result.status,"application/json; charset=utf-8",result.body.c_str());
 }
 void file(const char* path,const char* type){Serial.printf("[http] serving %s\n",path);auto file=LittleFS.open(path,"r");if(!file){server.send(503,"text/plain","Fichiers du portail absents : televerser LittleFS");return;}server.sendHeader("Cache-Control","no-store");server.sendHeader("Content-Security-Policy","default-src 'self'; img-src 'self' blob:; frame-ancestors 'none'; base-uri 'none'");server.streamFile(file,type);file.close();}
};
ConnectionConfig EspConnectionRuntime::loadConfig(){
#ifdef THERMOSTAT_MATTER
 // Never erase or write the stable firmware's NVS. Import only into the new partition.
 Preferences destination;
 if(destination.begin("thermostat",false)){
  if(!destination.isKey("connections")&&nvs_flash_init_partition("nvs_legacy")==ESP_OK){
   Preferences legacy;
   if(legacy.begin("thermostat",true,"nvs_legacy")){
    const size_t size=legacy.getBytesLength("connections");
    if(size>0&&size<=12000){std::string value(size,char(0));if(legacy.getBytes("connections",&value[0],size)==size&&destination.putBytes("connections",value.data(),size)==size){destination.putDouble("setpoint",legacy.getDouble("setpoint",kDefaultSetpoint));destination.putBool("heat-enabled",legacy.getBool("heat-enabled",true));Serial.println("[storage] stable configuration imported into Matter NVS");}}
    legacy.end();
   }
  }
  destination.end();
 }
#endif

 ConnectionConfig initial;initial.simulateShelly=false;char id[32];uint64_t rawMac=ESP.getEfuseMac();auto* mac=reinterpret_cast<const uint8_t*>(&rawMac);snprintf(id,sizeof(id),"thermostat-%02x%02x%02x",mac[3],mac[4],mac[5]);initial.deviceId=id;
 Preferences prefs;if(prefs.begin("thermostat",true)){size_t length=prefs.isKey("connections")?prefs.getBytesLength("connections"):0;std::string saved;if(length>0 && length<=12000){saved.resize(length);prefs.getBytes("connections",&saved[0],length);}prefs.end();if(!saved.empty()){ConnectionConfig result;std::string error;if(mergeConfig(initial,saved.c_str(),result,error)){result.simulateShelly=false;Serial.printf("[storage] configuration loaded; wifi_configured=%s shelly_host=%s shelly_enabled=%d watchdog=%d inverted=%d\n",result.wifiSsid.empty()?"no":"yes",result.shellyHost.empty()?"none":result.shellyHost.c_str(),result.shellyEnabled?1:0,result.watchdogId,result.inverted?1:0);return result;}}}Serial.println("[storage] no valid stored configuration");return initial;
}
std::string EspConnectionRuntime::apName(){char name[32];uint64_t rawMac=ESP.getEfuseMac();auto* mac=reinterpret_cast<const uint8_t*>(&rawMac);snprintf(name,sizeof(name),"Thermostat-%02X%02X%02X",mac[3],mac[4],mac[5]);return name;}
EspConnectionRuntime::EspConnectionRuntime(ConnectionManager& manager):impl_(new Impl(manager)){}
EspConnectionRuntime::~EspConnectionRuntime(){impl_->running=false;while(!impl_->httpDone||!impl_->ioDone)vTaskDelay(pdMS_TO_TICKS(5));impl_->server.stop();impl_->dns.stop();}
bool EspConnectionRuntime::start(){
 auto& i=*impl_;Serial.printf("[network] starting internal_heap=%u largest=%u\n",heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
 WiFi.onEvent([](arduino_event_id_t event,arduino_event_info_t info){
  if(event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED)Serial.printf("[wifi] disconnected reason=%u\n",unsigned(info.wifi_sta_disconnected.reason));
  else if(event==ARDUINO_EVENT_WIFI_STA_GOT_IP)Serial.printf("[wifi] DHCP ready ip=%s channel=%d RSSI=%d\n",WiFi.localIP().toString().c_str(),WiFi.channel(),WiFi.RSSI());
 });
 if(!LittleFS.begin(false)){Serial.println("[network] LittleFS mount failed");return false;}
 WiFi.persistent(false);if(!WiFi.mode(WIFI_STA)){Serial.println("[network] Wi-Fi initialization failed");return false;}
#ifdef THERMOSTAT_MATTER
 WiFi.enableIPv6();
#endif
 const char* headers[]={"Authorization"};i.server.collectHeaders(headers,1);
 i.server.on("/",HTTP_GET,[&i]{i.file("/web/index.html","text/html; charset=utf-8");});
 i.server.on("/style.css",HTTP_GET,[&i]{i.file("/web/style.css","text/css; charset=utf-8");});
 i.server.on("/app.js",HTTP_GET,[&i]{i.file("/web/app.js","application/javascript; charset=utf-8");});
 i.server.onNotFound([&i]{if(i.server.uri().startsWith("/api/"))i.api();else{i.server.sendHeader("Location","http://192.168.4.1/");i.server.send(302,"text/plain","");}});
 i.server.begin();i.dns.start(53,"*",IPAddress(192,168,4,1));
 i.running=true;i.httpDone=false;
 if(xTaskCreate([](void* context){auto* p=static_cast<Impl*>(context);Serial.println("[http] task started");while(p->running){p->server.handleClient();if(p->manager.active())p->dns.processNextRequest();vTaskDelay(pdMS_TO_TICKS(5));}p->httpDone=true;vTaskDelete(nullptr);},"connection-http",12288,&i,1,nullptr)!=pdPASS){i.httpDone=true;i.running=false;Serial.println("[network] HTTP task allocation failed");return false;}
 i.ioDone=false;
 if(xTaskCreate([](void* context){auto* p=static_cast<Impl*>(context);while(p->running){p->manager.process(p->backend,p->store);vTaskDelay(pdMS_TO_TICKS(40));}p->ioDone=true;vTaskDelete(nullptr);},"connection-io",16384,&i,1,nullptr)!=pdPASS){i.ioDone=true;i.running=false;Serial.println("[network] IO task allocation failed");return false;}
 return true;
}
}
#endif
