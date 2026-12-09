#include "NativeConnection.h"
#include "httplib.h"
#include <mosquitto.h>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <iostream>
#include <cstdlib>
#include <sys/stat.h>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)
static void briefPause(){std::this_thread::sleep_for(std::chrono::milliseconds(40));}
static std::atomic<int> telemetry{0};
int main(int argc,char** argv){
 char temp[]="/tmp/thermostat-portal-XXXXXX";char* directory=mkdtemp(temp);CHECK(directory);std::string root=directory;
 std::filesystem::create_directories(root+"/data");std::filesystem::create_directory_symlink(THERMOSTAT_TEST_PROJECT "/data/web",root+"/data/web");std::filesystem::create_directories(root+"/build");
 httplib::Server shelly;std::atomic<int> relayWrites{0},authRequests{0};bool output=false,running=false;std::string code;
 shelly.Post("/rpc",[&](const httplib::Request& req,httplib::Response& res){
  const auto auth=req.get_header_value("Authorization");if(auth.find("algorithm=SHA-256")==std::string::npos){res.status=401;res.set_header("WWW-Authenticate","Digest realm=\"shelly-test\", nonce=\"test-nonce\", algorithm=SHA-256, qop=\"auth\"");return;}authRequests++;
  JsonDocument request,response;CHECK(!deserializeJson(request,req.body));std::string method=request["method"].as<std::string>();response["id"]=1;auto r=response["result"].to<JsonObject>();
  if(method=="Shelly.GetDeviceInfo"){r["gen"]=3;r["id"]="shelly1g3-mock";}
  if(method=="Switch.GetStatus")r["output"]=output;
  if(method=="Switch.Set"){output=request["params"]["on"].as<bool>();relayWrites++;}
  if(method=="Script.List")r["scripts"].to<JsonArray>();if(method=="Script.Create")r["id"]=4;
  if(method=="Script.GetStatus")r["running"]=running;
  if(method=="Script.Start")running=true;if(method=="Script.Stop")running=false;
  if(method=="Script.PutCode")code=request["params"]["code"].as<std::string>();if(method=="Script.GetCode"){r["data"]=code;r["left"]=0;}
  std::string payload;serializeJson(response,payload);res.set_content(payload,"application/json");
 });
 CHECK(shelly.bind_to_port("127.0.0.1",18877));std::thread fake([&]{shelly.listen_after_bind();});
 ConnectionConfig initial;ConnectionManager manager(initial,true,"http://127.0.0.1:18876","test");manager.open();State state;state.sensorOnline=true;state.measurement=Measurement{18.6,52,0};state.heatingRequested=true;manager.publishState(state);
 {
  NativeConnection runtime(manager,root,18876);CHECK(runtime.start());
  if(argc>1 && std::string(argv[1])=="--preview"){
   std::cout<<"Preview: http://127.0.0.1:18876 code="<<manager.accessCode()<<std::endl;
   for(int i=0;i<600;i++)std::this_thread::sleep_for(std::chrono::seconds(1));
   shelly.stop();fake.join();std::filesystem::remove_all(root);return 0;
  }
  httplib::Client http("127.0.0.1",18876);http.set_connection_timeout(2);http.set_read_timeout(3);
  auto page=http.Get("/");CHECK(page&&page->status==200&&page->body.find("connexion")!=std::string::npos);CHECK(http.Get("/style.css")->status==200);
  CHECK(http.Get("/api/config")->status==401);JsonDocument login;login["code"]=manager.accessCode();std::string text;serializeJson(login,text);auto result=http.Post("/api/login",text,"application/json");CHECK(result&&result->status==200);JsonDocument response;CHECK(!deserializeJson(response,result->body));auto token=response["token"].as<std::string>();http.set_default_headers({{"Authorization","Bearer "+token}});
  CHECK(http.Put("/api/config","{","application/json")->status==400);
  CHECK(http.Put("/api/config",R"JSON({"wifi":{"ssid":"Maison (demo)","password":"thermostat"},"shelly":{"host":"127.0.0.1","port":18877,"password":"test-secret","simulate":false}})JSON","application/json")->status==202);
  auto scanReply=http.Post("/api/wifi/scan","{}","application/json");CHECK(scanReply&&scanReply->status==202);JsonDocument scanJob;CHECK(!deserializeJson(scanJob,scanReply->body));auto operationPath="/api/operations/"+std::to_string(scanJob["operation_id"].as<unsigned>());for(int i=0;i<100;i++){auto networks=http.Get("/api/wifi/networks");if(networks->body.find("Maison")!=std::string::npos)break;briefPause();}
  CHECK(http.Get("/api/wifi/networks")->body.find("Maison")!=std::string::npos);
  auto completion=http.Get(operationPath);CHECK(completion&&completion->status==200);JsonDocument completed;CHECK(!deserializeJson(completed,completion->body));CHECK(completed["state"]=="success");CHECK(completed["count"]==3);
  CHECK(http.Post("/api/wifi/connect","{}","application/json")->status==202);for(int i=0;i<100&&manager.report().wifi!="connected";i++)briefPause();CHECK(manager.report().wifi=="connected");
  CHECK(http.Post("/api/shelly/test","{}","application/json")->status==202);for(int i=0;i<100&&authRequests<2;i++)briefPause();CHECK(authRequests>=2);CHECK(relayWrites==0);
  CHECK(http.Post("/api/shelly/watchdog","{}","application/json")->status==202);for(int i=0;i<150&&manager.config().watchdogId<0;i++)briefPause();CHECK(manager.config().watchdogId==4);
  for(int i=0;i<150&&!manager.report().watchdogReady;i++)briefPause();CHECK(manager.report().watchdogReady);
  CHECK(http.Put("/api/config",R"JSON({"shelly":{"enabled":true}})JSON","application/json")->status==202);
  CHECK(http.Put("/api/setpoint",R"JSON({"setpoint":22})JSON","application/json")->status==202);CHECK(manager.takeSetpoint()==22);
  auto redacted=http.Get("/api/config");JsonDocument safeConfig;CHECK(!deserializeJson(safeConfig,redacted->body));CHECK(safeConfig["wifi"]["password"].isNull()&&safeConfig["shelly"]["password"].isNull()&&safeConfig["mqtt"]["password"].isNull());CHECK(safeConfig["wifi"]["hostname"]=="thermostat");
  for(int i=0;i<100&&!std::filesystem::exists(root+"/.connection.json");i++)briefPause();struct stat info{};CHECK(stat((root+"/.connection.json").c_str(),&info)==0);CHECK((info.st_mode&0777)==0600);
  if(argc>1){
   int port=std::atoi(argv[1]);auto* monitor=mosquitto_new("thermostat-test-monitor",true,nullptr);CHECK(monitor);
   mosquitto_connect_callback_set(monitor,+[](mosquitto* m,void*,int rc){if(!rc)mosquitto_subscribe(m,nullptr,"thermostat/test-device/status",1);});
   mosquitto_message_callback_set(monitor,+[](mosquitto*,void*,const mosquitto_message* m){if(m->payloadlen>0)telemetry++;});
   CHECK(mosquitto_connect(monitor,"127.0.0.1",port,30)==0);CHECK(mosquitto_loop_start(monitor)==0);
   std::string config="{\"mqtt\":{\"host\":\"127.0.0.1\",\"port\":"+std::to_string(port)+",\"tls\":false,\"enabled\":true,\"device_id\":\"test-device\"}}";
   CHECK(http.Put("/api/config",config,"application/json")->status==202);for(int i=0;i<250&&telemetry==0;i++)briefPause();if(telemetry==0){auto report=manager.report();std::cerr<<"MQTT state="<<report.mqtt<<" detail="<<report.mqttDetail<<" online="<<report.mqttOnline<<"\n";}CHECK(telemetry>0);CHECK(manager.report().mqttOnline);
   const char* value="21.5";CHECK(mosquitto_publish(monitor,nullptr,"thermostat/test-device/setpoint/set",4,value,1,false)==0);
   std::optional<double> incoming;for(int i=0;i<100&&!incoming;i++){briefPause();incoming=manager.takeSetpoint();}CHECK(incoming==21.5);
   for(auto mode:{OperatingMode::Eco,OperatingMode::Confort,OperatingMode::Auto}){
    const std::string command=std::string("{\"command\":\"mode\",\"value\":\"")+modeName(mode)+"\"}";
    CHECK(mosquitto_publish(monitor,nullptr,"thermostat/test-device/commands",command.size(),command.data(),1,false)==0);
    std::optional<OperatingMode> received;for(int i=0;i<100&&!received;i++){briefPause();received=manager.takeMode();}CHECK(received==mode);
   }
   mosquitto_disconnect(monitor);mosquitto_loop_stop(monitor,true);mosquitto_destroy(monitor);
  }
  CHECK(http.Post("/api/connection/close","{}","application/json")->status==200);CHECK(http.Get("/api/config")->status==423);
 }
 shelly.stop();fake.join();std::filesystem::remove_all(root);
 std::cout<<"HTTP portal, SHA-256 digest challenge, read-only Shelly test and watchdog passed\n";
 if(argc>1)std::cout<<"MQTT integration passed\n";
}
