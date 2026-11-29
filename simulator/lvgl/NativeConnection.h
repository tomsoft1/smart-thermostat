#pragma once
#include "connection/ShellyLink.h"
#include <atomic>
#include <thread>
#include <memory>
namespace thermostat {
class NativeConnection {
public:
 explicit NativeConnection(ConnectionManager&,std::string project,int port=8874);
 ~NativeConnection();
 bool start();
private:
 struct Impl;std::unique_ptr<Impl> impl_;
};
}
