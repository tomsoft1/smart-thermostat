#include "connection/MqttCommands.h"
#include "NativeConnection.h"
#include "httplib.h"
#include <curl/curl.h>
#include <mosquitto.h>
#include <fstream>
#include <sys/stat.h>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <ctime>
#include <limits>
namespace thermostat {
namespace {
class NativeStore final:public ConfigStore {
 std::string path_;
public:
 explicit NativeStore(std::string path):path_(std::move(path)){}
 bool save(const ConnectionConfig& c) override{
  const std::string temp=path_+".tmp";
  FILE* file=std::fopen(temp.c_str(),"w");if(!file)return false;
  if(chmod(temp.c_str(),0600)!=0){fclose(file);return false;}
  ConnectionConfig saved=c;saved.shellyEnabled=false;auto text=configJson(saved,true);bool ok=std::fwrite(text.data(),1,text.size(),file)==text.size();ok=std::fclose(file)==0&&ok;
  return ok && std::rename(temp.c_str(),path_.c_str())==0;
 }
};
class NativeRpc final:public RpcTransport {
public:
 bool mockOutput=false;int mockScript=-1;bool mockRunning=false;std::string mockCode;
 bool call(const ConnectionConfig& c,const std::string& method,JsonDocument& params,JsonDocument& result,std::string& error) override{
  result.clear();
  if(c.simulateShelly){
   if(c.shellyHost=="unreachable.demo"){error="Shelly injoignable (simulation)";return false;}
   if(method=="Shelly.GetDeviceInfo"){result["id"]="shelly1g3-demo";result["gen"]=3;}
   else if(method=="Switch.GetStatus")result["output"]=mockOutput;
   else if(method=="Switch.Set")mockOutput=params["on"].as<bool>();
   else if(method=="Script.List"){auto list=result["scripts"].to<JsonArray>();if(mockScript>=0){auto s=list.add<JsonObject>();s["name"]="Smart Thermostat watchdog";s["id"]=mockScript;}}
   else if(method=="Script.Create"){mockScript=1;result["id"]=1;}
   else if(method=="Script.GetStatus")result["running"]=mockRunning;
   else if(method=="Script.Stop")mockRunning=false;
   else if(method=="Script.Start")mockRunning=true;
   else if(method=="Script.PutCode")mockCode=params["code"].as<std::string>();
   else if(method=="Script.GetCode"){result["data"]=mockCode;result["left"]=0;}
   return true;
  }
  JsonDocument request;request["id"]=1;request["method"]=method;request["params"].set(params.as<JsonVariant>());std::string body;serializeJson(request,body);
  CURL* handle=curl_easy_init();if(!handle){error="Client HTTP indisponible";return false;}
  std::string response;auto* headers=curl_slist_append(nullptr,"Content-Type: application/json");
  curl_easy_setopt(handle,CURLOPT_URL,("http://"+c.shellyHost+":"+std::to_string(c.shellyPort)+"/rpc").c_str());
  curl_easy_setopt(handle,CURLOPT_POSTFIELDS,body.c_str());curl_easy_setopt(handle,CURLOPT_HTTPHEADER,headers);
  curl_easy_setopt(handle,CURLOPT_CONNECTTIMEOUT_MS,1200L);curl_easy_setopt(handle,CURLOPT_TIMEOUT_MS,3000L);curl_easy_setopt(handle,CURLOPT_NOSIGNAL,1L);curl_easy_setopt(handle,CURLOPT_PROXY,"");
  curl_easy_setopt(handle,CURLOPT_USERNAME,"admin");curl_easy_setopt(handle,CURLOPT_PASSWORD,c.shellyPassword.c_str());curl_easy_setopt(handle,CURLOPT_HTTPAUTH,CURLAUTH_DIGEST);
  curl_easy_setopt(handle,CURLOPT_WRITEFUNCTION,+[](char* data,size_t size,size_t count,void* context)->size_t{auto& text=*static_cast<std::string*>(context);size_t length=size*count;if(text.size()+length>16384)return 0;text.append(data,length);return length;});
  curl_easy_setopt(handle,CURLOPT_WRITEDATA,&response);
  auto code=curl_easy_perform(handle);long status=0;curl_easy_getinfo(handle,CURLINFO_RESPONSE_CODE,&status);curl_slist_free_all(headers);curl_easy_cleanup(handle);
  if(code!=CURLE_OK||status!=200){error=status==401?"Authentification Shelly refusee":"Shelly : erreur HTTP/reseau "+std::to_string(status);return false;}
  JsonDocument envelope;if(deserializeJson(envelope,response)||!envelope["error"].isNull()||envelope["result"].isUnbound()){error="Reponse RPC Shelly invalide";return false;}
  result.set(envelope["result"]);return true;
 }
};
class NativeWeatherHttp final:public WeatherTransport {
public:
 bool get(const std::string& url,std::string& body,std::string& error)override{
  auto* client=curl_easy_init();if(!client){error="Client meteo indisponible";return false;}
  body.clear();curl_easy_setopt(client,CURLOPT_URL,url.c_str());curl_easy_setopt(client,CURLOPT_CONNECTTIMEOUT_MS,2500L);curl_easy_setopt(client,CURLOPT_TIMEOUT_MS,6000L);curl_easy_setopt(client,CURLOPT_NOSIGNAL,1L);
  curl_easy_setopt(client,CURLOPT_WRITEFUNCTION,+[](char* data,size_t size,size_t count,void* context)->size_t{auto* out=static_cast<std::string*>(context);size_t bytes=size*count;if(out->size()+bytes>16384)return 0;out->append(data,bytes);return bytes;});curl_easy_setopt(client,CURLOPT_WRITEDATA,&body);
  auto result=curl_easy_perform(client);long status=0;curl_easy_getinfo(client,CURLINFO_RESPONSE_CODE,&status);curl_easy_cleanup(client);
  if(result!=CURLE_OK||status!=200){error="Service meteo indisponible";return false;}return true;
 }
};
class NativeBackend final:public ConnectionBackend {
 NativeWeatherHttp weatherHttp_;WeatherService weather_{weatherHttp_};
 NativeRpc rpc_;ShellyLink shelly_{rpc_};ConnectionReport report_;
 mosquitto* mqtt_=nullptr;std::atomic<bool> mqttConnected_{false};MqttCommands commands_;
 std::string mqttKey_,base_,caPath_;uint32_t lastPublish_=0,lastMqttAttempt_=0;std::atomic<int> mqttError_{0};std::string previousShellyState_;bool previousSensor_=true,previousShelly_=true,telemetryOnly_=false;
 bool startMqtt(const ConnectionConfig& c){
  stopMqtt();mqttError_=0;lastMqttAttempt_=connectionMillis();if(c.mqttHost.empty())return false;
  if(c.mqttTls && c.mqttCa.find("-----BEGIN CERTIFICATE-----")==std::string::npos){report_.mqttDetail="Certificat CA requis";return false;}
  telemetryOnly_=mqttTelemetryOnly(c);base_=mqttTopicBase(c);mqtt_=mosquitto_new(c.deviceId.c_str(),true,this);if(!mqtt_)return false;
  mosquitto_connect_callback_set(mqtt_,+[](mosquitto* m,void* user,int rc){auto* self=static_cast<NativeBackend*>(user);self->mqttConnected_=rc==0;self->mqttError_=rc;if(!rc){mosquitto_subscribe(m,nullptr,(self->base_+"/commands").c_str(),1);if(!self->telemetryOnly_)mosquitto_subscribe(m,nullptr,(self->base_+"/mode/set").c_str(),1);}if(!rc&&!self->telemetryOnly_){mosquitto_subscribe(m,nullptr,(self->base_+"/setpoint/set").c_str(),1);mosquitto_publish(m,nullptr,(self->base_+"/availability").c_str(),6,"online",1,true);}});
  mosquitto_disconnect_callback_set(mqtt_,+[](mosquitto*,void* user,int rc){auto* self=static_cast<NativeBackend*>(user);self->mqttConnected_=false;self->mqttError_=rc;});
  mosquitto_message_callback_set(mqtt_,+[](mosquitto*,void* user,const mosquitto_message* message){auto* self=static_cast<NativeBackend*>(user);if(message->payloadlen<0||message->payloadlen>512)return;self->commands_.receive(self->base_,message->topic,std::string(static_cast<char*>(message->payload),message->payloadlen)); });
  if(!c.mqttUser.empty())mosquitto_username_pw_set(mqtt_,c.mqttUser.c_str(),c.mqttPassword.c_str());
  if(c.mqttTls){
   FILE* f=std::fopen(caPath_.c_str(),"w");if(!f){stopMqtt();return false;}chmod(caPath_.c_str(),0600);std::fwrite(c.mqttCa.data(),1,c.mqttCa.size(),f);std::fclose(f);
   if(mosquitto_tls_set(mqtt_,caPath_.c_str(),nullptr,nullptr,nullptr,nullptr)!=MOSQ_ERR_SUCCESS){stopMqtt();return false;}
   mosquitto_tls_insecure_set(mqtt_,false);
  }
  if(!telemetryOnly_)mosquitto_will_set(mqtt_,(base_+"/availability").c_str(),7,"offline",1,true);mosquitto_reconnect_delay_set(mqtt_,2,30,true);
  int rc=mosquitto_connect(mqtt_,c.mqttHost.c_str(),c.mqttPort,30);
  if(rc==MOSQ_ERR_SUCCESS)rc=mosquitto_loop_start(mqtt_);if(rc!=MOSQ_ERR_SUCCESS){mqttError_=rc;std::fprintf(stderr,"[mqtt] native connect failed: %s (%d)\n",mosquitto_strerror(rc),rc);stopMqtt();return false;}return true;
 }
 void stopMqtt(){if(mqtt_){if(mqttConnected_&&!telemetryOnly_)mosquitto_publish(mqtt_,nullptr,(base_+"/availability").c_str(),7,"offline",1,true);mosquitto_disconnect(mqtt_);mosquitto_loop_stop(mqtt_,true);mosquitto_destroy(mqtt_);mqtt_=nullptr;}mqttConnected_=false;}
 void publish(const std::string& suffix,const std::string& value,bool retain=true){mosquitto_publish(mqtt_,nullptr,(base_+"/"+suffix).c_str(),static_cast<int>(value.size()),value.data(),1,retain);}
public:
 explicit NativeBackend(const std::string& project):caPath_(project+"/build/mqtt-ca.pem"){}
 ~NativeBackend(){stopMqtt();}
 bool simulated() const override{return true;}
 std::string address() const override{return "http://127.0.0.1:8874";}
 void provisioning(bool,const std::string&) override{}
 JobResult run(const ConnectionJob& j) override{
  if(j.kind=="weather_search"){JobResult result;result.ok=weather_.search(j.config.weather.location.name,result.locations,result.detail);return result;}
  if(j.kind=="wifi_scan"){report_.wifi="ready";report_.wifiDetail="Recherche simulee terminee";return {true,"Reseaux de demonstration disponibles",{{"Maison (demo)",-42,true},{"Atelier (demo)",-65,true},{"Invite ouvert (demo)",-72,false}},-1};}
  if(j.kind=="wifi_connect"){
   bool ok=j.config.wifiOpen||j.config.wifiPassword=="thermostat";report_.wifi=ok?"connected":"error";report_.wifiDetail=ok?"Connexion simulee reussie":"Mot de passe de demonstration : thermostat";report_.ssid=ok?j.config.wifiSsid:"";report_.ip=ok?"192.168.1.42 (demo)":"";return {ok,report_.wifiDetail,{},-1};
  }
  if(j.kind=="shelly_test"){auto result=shelly_.test(j.config);report_.shellyDetail=result.detail;report_.shelly=result.ok?"connected":"error";return result;}
  if(j.kind=="shelly_watchdog"){auto result=shelly_.install(j.config);report_.shellyDetail=result.detail;return result;}
  if(j.kind=="mqtt_test"){
   bool started=startMqtt(j.config);for(int i=0;started && !mqttConnected_ && i<30;i++)std::this_thread::sleep_for(std::chrono::milliseconds(100));
   bool ok=mqttConnected_;report_.mqtt=ok?"connected":"error";report_.mqttDetail=ok?"Broker MQTT joignable":"Connexion MQTT refusee ou expiree";return {ok,report_.mqttDetail,{},-1};
  }
  return {false,"Operation inconnue",{},-1};
 }
 ConnectionReport tick(const ConnectionConfig& c,const State& state) override{
  uint32_t now=connectionMillis();shelly_.tick(c,state,report_,now);
  ConnectionConfig mqttConfig=c;mqttConfig.weather={};mqttConfig.wifiPassword.clear();mqttConfig.shellyPassword.clear();std::string key=configJson(mqttConfig,true);
  if(c.mqttEnabled && (key!=mqttKey_ || (!mqtt_&&uint32_t(now-lastMqttAttempt_)>=5000))){mqttKey_=key;startMqtt(c);}
  if(!c.mqttEnabled && mqtt_)stopMqtt();report_.mqttOnline=mqttConnected_;
  if(c.mqttEnabled){report_.mqtt=mqttConnected_?"connected":mqttError_?"error":"connecting";report_.mqttDetail=mqttConnected_?"Publie et recoit les consignes":mqttError_?"MQTT : verifier TLS, identifiants et reseau":"Connexion au broker en cours";}
  report_.weather=weather_.tick(c.weather,true,std::time(nullptr),now);
  if(mqttConnected_ && uint32_t(now-lastPublish_)>=5000){
   lastPublish_=now;
   auto event=mqttEventsJson(previousSensor_,previousShelly_,previousShellyState_,state,report_,telemetryOnly_);
    if(!event.empty())publish(mqttTelemetryOnly(c)?"telemetry":"events",event,false);
    previousSensor_=state.sensorOnline;previousShelly_=report_.shellyOnline;previousShellyState_=report_.shelly;
    auto telemetry=mqttTelemetryJson(state,report_);if(!telemetry.empty())publish("telemetry",telemetry,false);
   if(!telemetryOnly_){JsonDocument status;if(report_.weather.available&&!report_.weather.stale)mqttWeatherJson(status["weather"].to<JsonObject>(),report_.weather);status["setpoint"]=state.setpoint;status["heating_requested"]=state.heatingRequested;
   publish("setpoint/state",std::to_string(state.setpoint));publish("heating/state",state.heatingRequested?"ON":"OFF");publish("shelly/availability",report_.shellyOnline?"online":"offline");
   if(state.sensorOnline&&state.measurement){status["temperature"]=state.measurement->temperature;status["humidity"]=state.measurement->humidity;publish("temperature",std::to_string(state.measurement->temperature));publish("humidity",std::to_string(state.measurement->humidity));}
   if(report_.actualRelay){status["relay_on"]=*report_.actualRelay;publish("relay/state",*report_.actualRelay?"ON":"OFF");}
   std::string payload;serializeJson(status,payload);publish("status",payload);

   }
  }
  report_.hostname=c.hostname;
  return report_;
 }
 std::optional<double> takeMqttSetpoint() override{return commands_.takeSetpoint();}
 std::optional<OperatingMode> takeMode() override{return commands_.takeMode();}
};
}
struct NativeConnection::Impl {
 ConnectionManager& manager;std::string project;int port;httplib::Server server;std::atomic<bool> running{false};std::thread http,worker;
 NativeBackend backend;NativeStore store;
 Impl(ConnectionManager& m,std::string root,int p):manager(m),project(std::move(root)),port(p),backend(project),store(project+"/.connection.json"){}
};
NativeConnection::NativeConnection(ConnectionManager& m,std::string root,int port):impl_(new Impl(m,std::move(root),port)){}
NativeConnection::~NativeConnection(){impl_->running=false;impl_->server.stop();if(impl_->http.joinable())impl_->http.join();if(impl_->worker.joinable())impl_->worker.join();}
bool NativeConnection::start(){
 auto& i=*impl_;curl_global_init(CURL_GLOBAL_DEFAULT);mosquitto_lib_init();i.server.set_payload_max_length(12000);
 i.server.set_default_headers({{"Cache-Control","no-store"},{"X-Content-Type-Options","nosniff"},{"Referrer-Policy","no-referrer"},{"Content-Security-Policy","default-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'"}});
 if(!i.server.set_mount_point("/",i.project+"/data/web"))return false;
 auto api=[&i](const httplib::Request& request,httplib::Response& response){std::string token=request.get_header_value("Authorization");if(token.rfind("Bearer ",0)==0)token.erase(0,7);else token.clear();auto result=i.manager.api(request.method,request.path,request.body,token);response.status=result.status;response.set_content(result.body,"application/json; charset=utf-8");};
 i.server.Get("/api/.*",api);i.server.Post("/api/.*",api);i.server.Put("/api/.*",api);
 if(!i.server.bind_to_port("127.0.0.1",i.port))return false;
 i.running=true;i.http=std::thread([&i]{i.server.listen_after_bind();});i.worker=std::thread([&i]{while(i.running){i.manager.process(i.backend,i.store);std::this_thread::sleep_for(std::chrono::milliseconds(40));}});return true;
}
}
