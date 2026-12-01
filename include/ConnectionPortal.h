#pragma once
#include <cstdint>
#include <string>
namespace thermostat {
class ConnectionPortal {
public:virtual ~ConnectionPortal()=default;
 virtual void open()=0;virtual void close()=0;
 virtual bool active() const=0;
 virtual std::string address() const=0;
 virtual std::string accessCode() const=0;
 virtual std::string networkName() const=0;
 virtual std::string networkPassword() const=0;
 virtual uint32_t remainingSeconds() const { return 0; }
};
}
