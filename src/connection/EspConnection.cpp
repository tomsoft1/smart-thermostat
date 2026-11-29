#include "connection/EspConnection.h"
#ifdef ARDUINO_ARCH_ESP32
#include "connection/ShellyLink.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <PubSubClient.h>
#include <esp_wifi.h>
#include <mbedtls/sha256.h>
#include <cstdlib>
#include <ctime>
namespace thermostat {
namespace {
std::string sha256(const std::string& text){unsigned char hash[32];mbedtls_sha256_ret(reinterpret_cast<const unsigned char*>(text.data()),text.size(),hash,0);char hex[65];for(int i=0;i<32;i++)snprintf(hex+i*2,3,"%02x",hash[i]);return hex;}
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
 bool save(const ConnectionConfig& c) override{Preferences preferences;if(!preferences.begin("thermostat",false))return false;ConnectionConfig saved=c;saved.shellyEnabled=false;auto text=configJson(saved,true);bool ok=preferences.putBytes("connections",text.data(),text.size())==text.size();preferences.end();return ok;}
};
class EspBackend final:public ConnectionBackend {
 EspRpc rpc_;ShellyLink shelly_{rpc_};ConnectionReport report_;
 WiFiClient plain_;WiFiClientSecure secure_;PubSubClient mqtt_;
 ConnectionConfig mqttConfig_;std::string mqttKey_,base_;std::optional<double> incoming_;
 bool ap_=false,mdns_=false,bootWifi_=false;uint32_t lastConnect_=0,lastPublish_=0;
 bool previousSensor_=true,previousShelly_=true;
 void stopMqtt(){if(mqtt_.connected())mqtt_.publish((base_+"/availability").c_str(),"offline",true);mqtt_.disconnect();plain_.stop();secure_.stop();}
 void publish(const char* suffix,const std::string& payload,bool retained=true){mqtt_.publish((base_+"/"+suffix).c_str(),payload.c_str(),retained);}
public:
 EspBackend(){mqtt_.setBufferSize(2048);mqtt_.setSocketTimeout(2);mqtt_.setKeepAlive(30);secure_.setTimeout(2000);secure_.setHandshakeTimeout(5);
  mqtt_.setCallback([this](char* topic,uint8_t* payload,unsigned length){
   if(std::string(topic)!=base_+"/setpoint/set"||length>32)return;std::string text(reinterpret_cast<char*>(payload),length);char* end=nullptr;double value=strtod(text.c_str(),&end);Controller validator;
   if(end==text.c_str()+text.size()&&validator.setSetpoint(value))incoming_=value;
  });
 }
 bool simulated() const override{return false;}
 std::string address() const override{return "http://192.168.4.1";}
 void provisioning(bool active,const std::string& code) override{
  if(active==ap_)return;
  if(active){WiFi.mode(WIFI_AP_STA);WiFi.softAPConfig(IPAddress(192,168,4,1),IPAddress(192,168,4,1),IPAddress(255,255,255,0));
   ap_=WiFi.softAP(EspConnectionRuntime::apName().c_str(),code.c_str());
  }else{WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);ap_=false;}
 }
 JobResult run(const ConnectionJob& j) override{
  if(j.kind=="wifi_scan"){
   WiFi.mode(ap_?WIFI_AP_STA:WIFI_STA);WiFi.scanDelete();int count=WiFi.scanNetworks(true);uint32_t start=millis();
   while(count==WIFI_SCAN_RUNNING && uint32_t(millis()-start)<15000&&!j.cancelled->load()){vTaskDelay(pdMS_TO_TICKS(20));count=WiFi.scanComplete();}
   JobResult result;result.ok=count>=0&&!j.cancelled->load();result.detail=result.ok?"Recherche Wi-Fi terminee":"Echec de recherche Wi-Fi";
   for(int i=0;i<count&&result.networks.size()<20;i++){std::string ssid=WiFi.SSID(i).c_str();if(ssid.empty())continue;bool found=false;for(const auto& n:result.networks)if(n.ssid==ssid)found=true;
    if(!found)result.networks.push_back({ssid,WiFi.RSSI(i),WiFi.encryptionType(i)!=WIFI_AUTH_OPEN});}
   if(count<0)esp_wifi_scan_stop();WiFi.scanDelete();report_.wifi=result.ok?"ready":"error";report_.wifiDetail=result.detail;return result;
  }
  if(j.kind=="wifi_connect"){
   WiFi.persistent(false);WiFi.mode(ap_?WIFI_AP_STA:WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(j.config.wifiSsid.c_str(),j.config.wifiOpen?nullptr:j.config.wifiPassword.c_str());
   uint32_t start=millis();while(WiFi.status()!=WL_CONNECTED&&uint32_t(millis()-start)<20000&&!j.cancelled->load())vTaskDelay(pdMS_TO_TICKS(20));
   if(j.cancelled->load()){WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);}
   bool ok=WiFi.status()==WL_CONNECTED;report_.wifiDetail=ok?"Connecte au reseau local":"Echec Wi-Fi : verifier SSID et mot de passe";report_.wifi=ok?"connected":"error";bootWifi_=true;return {ok,report_.wifiDetail,{},-1};
  }
  if(j.kind=="shelly_test")return shelly_.test(j.config);
  if(j.kind=="shelly_watchdog")return shelly_.install(j.config);
  if(j.kind=="mqtt_test"){
   ConnectionConfig test=j.config;test.mqttEnabled=true;lastConnect_=millis()-5000;State state;tick(test,state);
   bool ok=mqtt_.connected();report_.mqttDetail=ok?"Broker MQTT joignable":"Connexion MQTT refusee ou expiree";return {ok,report_.mqttDetail,{},-1};
  }
  return {false,"Operation inconnue",{},-1};
 }
 ConnectionReport tick(const ConnectionConfig& c,const State& state) override{
  uint32_t now=millis();if(!bootWifi_&&!c.wifiSsid.empty()){
   bootWifi_=true;WiFi.persistent(false);WiFi.mode(ap_?WIFI_AP_STA:WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(c.wifiSsid.c_str(),c.wifiOpen?nullptr:c.wifiPassword.c_str());
  }
  if(WiFi.status()==WL_CONNECTED){report_.wifi="connected";report_.ssid=WiFi.SSID().c_str();report_.ip=WiFi.localIP().toString().c_str();report_.wifiDetail="Connecte au reseau local";
   if(!mdns_){mdns_=MDNS.begin(c.deviceId.c_str());configTzTime("CET-1CEST,M3.5.0,M10.5.0/3","pool.ntp.org","time.nist.gov");}
  }else{report_.ssid.clear();report_.ip.clear();if(report_.wifi=="connected"){report_.wifi="error";report_.wifiDetail="Connexion Wi-Fi perdue";}}
  shelly_.tick(c,state,report_,now);
  JsonDocument key;key["host"]=c.mqttHost;key["port"]=c.mqttPort;key["user"]=c.mqttUser;key["password"]=c.mqttPassword;key["tls"]=c.mqttTls;key["ca"]=c.mqttCa;key["id"]=c.deviceId;std::string serialized;serializeJson(key,serialized);
  if(serialized!=mqttKey_){stopMqtt();mqttConfig_=c;mqttKey_=serialized;base_="thermostat/"+c.deviceId;lastConnect_=now-5000;
   if(c.mqttTls){secure_.setCACert(mqttConfig_.mqttCa.c_str());mqtt_.setClient(secure_);}else mqtt_.setClient(plain_);mqtt_.setServer(mqttConfig_.mqttHost.c_str(),c.mqttPort);
  }
  if(!c.mqttEnabled){if(mqtt_.connected())stopMqtt();report_.mqtt="idle";report_.mqttDetail="Desactive";}
  else if(WiFi.status()!=WL_CONNECTED){report_.mqtt="error";report_.mqttDetail="Wi-Fi non connecte";}
  else if(c.mqttTls && (c.mqttCa.empty() || time(nullptr)<1700000000)){report_.mqtt="error";report_.mqttDetail="TLS : certificat CA et heure NTP requis";}
  else{
   if(!mqtt_.connected()&&uint32_t(now-lastConnect_)>=5000){lastConnect_=now;
    if(mqtt_.connect(c.deviceId.c_str(),c.mqttUser.empty()?nullptr:c.mqttUser.c_str(),c.mqttPassword.c_str(),(base_+"/availability").c_str(),1,true,"offline")){
     mqtt_.publish((base_+"/availability").c_str(),"online",true);mqtt_.subscribe((base_+"/setpoint/set").c_str(),1);
    }
   }
   mqtt_.loop();report_.mqtt=mqtt_.connected()?"connected":"error";report_.mqttDetail=mqtt_.connected()?"Publie et recoit les consignes":"Broker indisponible ou authentification refusee";
   if(mqtt_.connected()&&uint32_t(now-lastPublish_)>=5000){lastPublish_=now;JsonDocument status;status["setpoint"]=state.setpoint;status["sensor_online"]=state.sensorOnline;status["heating_requested"]=state.heatingRequested;status["shelly_online"]=report_.shellyOnline;
    publish("setpoint/state",std::to_string(state.setpoint));publish("heating/state",state.heatingRequested?"ON":"OFF");publish("shelly/availability",report_.shellyOnline?"online":"offline");
    if(state.sensorOnline&&state.measurement){status["temperature"]=state.measurement->temperature;status["humidity"]=state.measurement->humidity;publish("temperature",std::to_string(state.measurement->temperature));publish("humidity",std::to_string(state.measurement->humidity));}
    if(report_.actualRelay){status["relay_on"]=*report_.actualRelay;publish("relay/state",*report_.actualRelay?"ON":"OFF");}
    std::string payload;serializeJson(status,payload);publish("status",payload);
    if(previousSensor_!=state.sensorOnline||previousShelly_!=report_.shellyOnline)publish("events",payload,false);previousSensor_=state.sensorOnline;previousShelly_=report_.shellyOnline;
   }
  }
  report_.mqttOnline=mqtt_.connected();return report_;
 }
 std::optional<double> takeMqttSetpoint() override{auto result=incoming_;incoming_.reset();return result;}
};
}
struct EspConnectionRuntime::Impl {
 ConnectionManager& manager;EspBackend backend;EspStore store;WebServer server{80};DNSServer dns;
 std::atomic<bool> running{false},httpDone{true},ioDone{true};
 explicit Impl(ConnectionManager& value):manager(value){}
 void api(){
  if(server.method()!=HTTP_GET&&server.method()!=HTTP_PUT&&server.method()!=HTTP_POST){server.send(405,"application/json","{\"error\":\"Methode non autorisee\"}");return;}
  auto token=server.header("Authorization");if(token.startsWith("Bearer "))token=token.substring(7);else token="";
  auto result=manager.api(server.method()==HTTP_GET?"GET":server.method()==HTTP_PUT?"PUT":"POST",server.uri().c_str(),server.arg("plain").c_str(),token.c_str());
  server.sendHeader("Cache-Control","no-store");server.sendHeader("X-Content-Type-Options","nosniff");server.send(result.status,"application/json; charset=utf-8",result.body.c_str());
 }
 void file(const char* path,const char* type){auto file=LittleFS.open(path,"r");if(!file){server.send(503,"text/plain","Fichiers du portail absents : televerser LittleFS");return;}server.sendHeader("Cache-Control","no-store");server.sendHeader("Content-Security-Policy","default-src 'self'; frame-ancestors 'none'; base-uri 'none'");server.streamFile(file,type);file.close();}
};
ConnectionConfig EspConnectionRuntime::loadConfig(){
 ConnectionConfig initial;initial.simulateShelly=false;char id[32];snprintf(id,sizeof(id),"thermostat-%06llx",static_cast<unsigned long long>(ESP.getEfuseMac()&0xffffff));initial.deviceId=id;
 Preferences prefs;if(prefs.begin("thermostat",true)){size_t length=prefs.getBytesLength("connections");std::string saved;if(length>0 && length<=12000){saved.resize(length);prefs.getBytes("connections",&saved[0],length);}prefs.end();if(!saved.empty()){ConnectionConfig result;std::string error;if(mergeConfig(initial,saved.c_str(),result,error)){result.simulateShelly=false;return result;}}}return initial;
}
std::string EspConnectionRuntime::apName(){char name[32];snprintf(name,sizeof(name),"Thermostat-%06llX",static_cast<unsigned long long>(ESP.getEfuseMac()&0xffffff));return name;}
EspConnectionRuntime::EspConnectionRuntime(ConnectionManager& manager):impl_(new Impl(manager)){}
EspConnectionRuntime::~EspConnectionRuntime(){impl_->running=false;while(!impl_->httpDone||!impl_->ioDone)vTaskDelay(pdMS_TO_TICKS(5));impl_->server.stop();impl_->dns.stop();}
bool EspConnectionRuntime::start(){
 auto& i=*impl_;if(!LittleFS.begin(false))return false;const char* headers[]={"Authorization"};i.server.collectHeaders(headers,1);
 i.server.on("/",HTTP_GET,[&i]{i.file("/web/index.html","text/html; charset=utf-8");});
 i.server.on("/style.css",HTTP_GET,[&i]{i.file("/web/style.css","text/css; charset=utf-8");});
 i.server.on("/app.js",HTTP_GET,[&i]{i.file("/web/app.js","application/javascript; charset=utf-8");});
 i.server.onNotFound([&i]{if(i.server.uri().startsWith("/api/"))i.api();else{i.server.sendHeader("Location","http://192.168.4.1/");i.server.send(302,"text/plain","");}});
 i.server.begin();i.dns.start(53,"*",IPAddress(192,168,4,1));
 i.running=true;i.httpDone=false;
 if(xTaskCreate([](void* context){auto* p=static_cast<Impl*>(context);while(p->running){p->server.handleClient();if(p->manager.active())p->dns.processNextRequest();vTaskDelay(pdMS_TO_TICKS(5));}p->httpDone=true;vTaskDelete(nullptr);},"connection-http",12288,&i,1,nullptr)!=pdPASS){i.httpDone=true;i.running=false;return false;}
 i.ioDone=false;
 if(xTaskCreate([](void* context){auto* p=static_cast<Impl*>(context);while(p->running){p->manager.process(p->backend,p->store);vTaskDelay(pdMS_TO_TICKS(40));}p->ioDone=true;vTaskDelete(nullptr);},"connection-io",16384,&i,1,nullptr)!=pdPASS){i.ioDone=true;i.running=false;return false;}
 return true;
}
}
#endif
