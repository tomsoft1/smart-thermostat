#pragma once
#include "Connection.h"
namespace thermostat {
class RpcTransport {
public:virtual ~RpcTransport()=default;
 virtual bool call(const ConnectionConfig&,const std::string& method,JsonDocument& params,JsonDocument& result,std::string& error)=0;
};
class ShellyLink {
public:
 explicit ShellyLink(RpcTransport& rpc):rpc_(rpc){}
 JobResult test(const ConnectionConfig&);
 JobResult install(const ConnectionConfig&);
 void tick(const ConnectionConfig&,const State&,ConnectionReport&,uint32_t now);
private:
 bool verify(const ConnectionConfig&,std::string& error);
 RpcTransport& rpc_;
 uint32_t lastPoll_=0;
 bool first_=true,wasEnabled_=false;
 bool prevSensor_=false,prevEnabled_=true,prevManual_=false,prevHeat_=false;
 ConnectionConfig previous_;
};
}
