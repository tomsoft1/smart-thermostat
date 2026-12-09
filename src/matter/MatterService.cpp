#include "matter/MatterService.h"
#ifdef THERMOSTAT_MATTER
#include <Arduino.h>
#include <Matter.h>
// Core 3.3.8 does not track the precompiled CHIP Bluetooth dependency.
// Mark BLE as used before initArduino(), otherwise its RAM is returned to the
// heap and subsequent controller initialization corrupts live allocations.
#include <esp32-hal-bt-mem.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <platform/CommissionableDataProvider.h>
#include <platform/ConnectivityManager.h>
#include <platform/CHIPDeviceLayer.h>
#include <app/server/Server.h>
#include <setup_payload/SetupPayload.h>
#include <setup_payload/ManualSetupPayloadGenerator.h>
#include <setup_payload/QRCodeSetupPayloadGenerator.h>
#include <crypto/CHIPCryptoPAL.h>
#include <cstring>
namespace thermostat {
namespace {
using namespace chip;
using namespace chip::app::Clusters;
// Development attestation (SDK VID/PID), but unique installation PIN/salt per device.
// This provider never falls back to the public SDK example passcode.
class SetupProvider final:public DeviceLayer::CommissionableDataProvider {
 struct Credentials {uint32_t magic,pin;uint16_t discriminator;uint8_t salt[16];} data_{};
 uint8_t verifier_[Crypto::kSpake2p_VerifierSerialized_Length]{};
public:
 bool begin(){
  Preferences p;if(!p.begin("matter-setup",false))return false;
  if(p.isKey("credentials")){
   if(p.getBytesLength("credentials")!=sizeof(data_)||p.getBytes("credentials",&data_,sizeof(data_))!=sizeof(data_)){p.end();return false;}
  }else{
   data_.magic=0x4d545231;do{data_.pin=1+esp_random()%99999998;}while(!SetupPayload::IsValidSetupPIN(data_.pin));
   data_.discriminator=esp_random()&0xfff;esp_fill_random(data_.salt,sizeof(data_.salt));
   if(p.putBytes("credentials",&data_,sizeof(data_))!=sizeof(data_)){p.end();return false;}
  }
  p.end();if(data_.magic!=0x4d545231||!SetupPayload::IsValidSetupPIN(data_.pin)||data_.discriminator>4095)return false;
  Crypto::Spake2pVerifier verifier;MutableByteSpan out(verifier_);
  return verifier.Generate(1000,ByteSpan(data_.salt),data_.pin)==CHIP_NO_ERROR&&verifier.Serialize(out)==CHIP_NO_ERROR;
 }
 CHIP_ERROR GetSetupDiscriminator(uint16_t& v)override{v=data_.discriminator;return CHIP_NO_ERROR;}
 CHIP_ERROR SetSetupDiscriminator(uint16_t)override{return CHIP_ERROR_NOT_IMPLEMENTED;}
 CHIP_ERROR GetSetupPasscode(uint32_t& v)override{v=data_.pin;return CHIP_NO_ERROR;}
 CHIP_ERROR SetSetupPasscode(uint32_t)override{return CHIP_ERROR_NOT_IMPLEMENTED;}
 CHIP_ERROR GetSpake2pIterationCount(uint32_t& v)override{v=1000;return CHIP_NO_ERROR;}
 CHIP_ERROR GetSpake2pSalt(MutableByteSpan& out)override{if(out.size()<sizeof(data_.salt))return CHIP_ERROR_BUFFER_TOO_SMALL;memcpy(out.data(),data_.salt,sizeof(data_.salt));out.reduce_size(sizeof(data_.salt));return CHIP_NO_ERROR;}
 CHIP_ERROR GetSpake2pVerifier(MutableByteSpan& out,size_t& size)override{size=sizeof(verifier_);if(out.size()<size)return CHIP_ERROR_BUFFER_TOO_SMALL;memcpy(out.data(),verifier_,size);out.reduce_size(size);return CHIP_NO_ERROR;}
 bool payloads(std::string& manual,std::string& qr){
  SetupPayload p;p.version=0;p.vendorID=CONFIG_DEVICE_VENDOR_ID;p.productID=CONFIG_DEVICE_PRODUCT_ID;
  p.commissioningFlow=CommissioningFlow::kStandard;p.discriminator.SetLongValue(data_.discriminator);p.setUpPINCode=data_.pin;
  RendezvousInformationFlags flags;flags.Set(RendezvousInformationFlag::kOnNetwork);flags.Set(RendezvousInformationFlag::kBLE);p.rendezvousInformation.SetValue(flags);
  return ManualSetupPayloadGenerator(p).payloadDecimalStringRepresentation(manual)==CHIP_NO_ERROR&&QRCodeSetupPayloadGenerator(p).payloadBase38Representation(qr)==CHIP_NO_ERROR;
 }
};
}
struct MatterService::Impl {
 SetupProvider credentials;MatterThermostat thermostat;MatterBridge bridge;
 std::atomic<bool> networkPending{false};std::optional<MatterWifi> provisionedWifi;
 MatterReport info;bool attempted=false,publishing=false;uint32_t lastSync=0;int lastTemperature=INT16_MIN,lastMode=-1;
 std::string manual,qr;
 Impl(){info.supported=true;info.detail="En attente du Wi-Fi";}
 void attr(uint32_t id,esp_matter_attr_val_t value){thermostat.updateAttributeVal(Thermostat::Id,id,&value);}
 bool start(const State& state){
  attempted=true;info.detail="Initialisation Matter";
  Serial.printf("[matter] starting internal_heap=%u largest=%u heap_integrity=%s\n",heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),heap_caps_check_integrity_all(true)?"ok":"failed");
  if(!credentials.begin()){info.detail="Erreur de stockage des identifiants Matter";return false;}
  // Ordinary allocations prefer PSRAM; explicit DMA/radio allocations stay internal.
  heap_caps_malloc_extmem_enable(0);
  if(!thermostat.begin(MatterThermostat::THERMOSTAT_SEQ_OP_HEATING)){info.detail="Creation du thermostat Matter impossible";return false;}
  DeviceLayer::SetCommissionableDataProvider(&credentials);
  thermostat.onChangeHeatingSetpoint([this](double v){return publishing||bridge.setpoint(v);});
  thermostat.onChangeMode([this](MatterThermostat::ThermostatMode_t v){return publishing||bridge.mode(unsigned(v));});
  publishing=true;
  auto* ep=esp_matter::endpoint::get(esp_matter::node::get(),thermostat.getEndPointId());
  auto* cluster=esp_matter::cluster::get(ep,Thermostat::Id);
  if(!esp_matter::attribute::get(cluster,Thermostat::Attributes::MaxHeatSetpointLimit::Id))esp_matter::cluster::thermostat::attribute::create_max_heat_setpoint_limit(cluster,int16_t(kMaxSetpoint*100));
  if(!esp_matter::attribute::get(cluster,Thermostat::Attributes::MinHeatSetpointLimit::Id))esp_matter::cluster::thermostat::attribute::create_min_heat_setpoint_limit(cluster,int16_t(kMinSetpoint*100));
  auto maximum=esp_matter_int16(int16_t(kMaxSetpoint*100));thermostat.setAttributeVal(Thermostat::Id,Thermostat::Attributes::MaxHeatSetpointLimit::Id,&maximum);
  auto target=esp_matter_int16(int16_t(std::lround(state.setpoint*100)));thermostat.setAttributeVal(Thermostat::Id,Thermostat::Attributes::OccupiedHeatingSetpoint::Id,&target);
  auto mode=esp_matter_enum8(state.enabled?4:0);thermostat.setAttributeVal(Thermostat::Id,Thermostat::Attributes::SystemMode::Id,&mode);
  auto absent=esp_matter_nullable_int16(nullable<int16_t>());thermostat.setAttributeVal(Thermostat::Id,Thermostat::Attributes::LocalTemperature::Id,&absent);
  publishing=false;
  if(esp_matter::start([](const chip::DeviceLayer::ChipDeviceEvent* event,intptr_t context){if(event->Type==chip::DeviceLayer::DeviceEventType::kCommissioningComplete)reinterpret_cast<Impl*>(context)->networkPending=true;},reinterpret_cast<intptr_t>(this))!=ESP_OK){info.detail="Demarrage Matter impossible";return false;}
  DeviceLayer::PlatformMgr().LockChipStack();

  auto& windows=chip::Server::GetInstance().GetCommissioningWindowManager();windows.CloseCommissioningWindow();
  DeviceLayer::SetCommissionableDataProvider(&credentials);
  DeviceLayer::ConnectivityMgr().SetBLEAdvertisingEnabled(false);
  DeviceLayer::PlatformMgr().UnlockChipStack();
  if(!credentials.payloads(manual,qr)){info.detail="Identifiants Matter non disponibles";return false;}
  Serial.printf("[matter] endpoint=%u internal_heap=%u largest_internal=%u\n",thermostat.getEndPointId(),heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
  info.started=true;info.detail="Matter pret; ouvrir l'appairage depuis le portail";return true;
 }
 void update(const State& state,bool connected){
  if(!attempted&&connected)start(state);
  if(!info.started)return;
  DeviceLayer::PlatformMgr().LockChipStack();
  info.commissioned=Matter.isDeviceCommissioned();info.windowOpen=chip::Server::GetInstance().GetCommissioningWindowManager().IsCommissioningWindowOpen();
  if(uint32_t(millis()-lastSync)>=1000){
   lastSync=millis();publishing=true;
   thermostat.setHeatingSetpoint(state.setpoint);
   // Arduino Core 3.3.8 setMode(HEAT) rejects HeatingOnly; write the validated attribute directly.
   const int mode=state.enabled?4:0;if(mode!=lastMode){attr(Thermostat::Attributes::SystemMode::Id,esp_matter_enum8(mode));lastMode=mode;}
   auto value=state.sensorOnline&&state.measurement?esp_matter_nullable_int16(nullable<int16_t>(int16_t(std::lround(state.measurement->temperature*100)))):esp_matter_nullable_int16(nullable<int16_t>());
   const int temperature=state.sensorOnline&&state.measurement?int(std::lround(state.measurement->temperature*100)):INT16_MIN;
   if(temperature!=lastTemperature){attr(Thermostat::Attributes::LocalTemperature::Id,value);lastTemperature=temperature;}
   publishing=false;
  }
  DeviceLayer::PlatformMgr().UnlockChipStack();
  if(connected&&networkPending.exchange(false)){
   wifi_config_t config{};wifi_ap_record_t ap{};
   if(esp_wifi_get_config(WIFI_IF_STA,&config)==ESP_OK&&esp_wifi_sta_get_ap_info(&ap)==ESP_OK){
    provisionedWifi=MatterWifi{std::string(reinterpret_cast<const char*>(config.sta.ssid),strnlen(reinterpret_cast<const char*>(config.sta.ssid),sizeof(config.sta.ssid))),std::string(reinterpret_cast<const char*>(config.sta.password),strnlen(reinterpret_cast<const char*>(config.sta.password),sizeof(config.sta.password))),ap.authmode==WIFI_AUTH_OPEN};
   }
  }
  info.manualCode=info.windowOpen?manual:"";info.qrPayload=info.windowOpen?qr:"";
  info.detail=info.windowOpen?"Appairage ouvert pendant 5 minutes":info.commissioned?"Thermostat associe":"Matter pret pour appairage";
  info.freeInternal=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);info.largestInternal=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 }
};
MatterService::MatterService():impl_(new Impl){}
MatterService::~MatterService()=default;
void MatterService::tick(const State& s,bool connected){impl_->update(s,connected);}
MatterReport MatterService::report()const{return impl_->info;}
std::optional<MatterWifi> MatterService::takeWifi(){auto value=std::move(impl_->provisionedWifi);impl_->provisionedWifi.reset();return value;}
bool MatterService::openPairing(){
 if(!impl_->info.started||!Matter.isWiFiConnected())return false;
 DeviceLayer::PlatformMgr().LockChipStack();auto& w=chip::Server::GetInstance().GetCommissioningWindowManager();
 auto error=w.IsCommissioningWindowOpen()?CHIP_NO_ERROR:w.OpenBasicCommissioningWindow(System::Clock::Seconds32(300),CommissioningWindowAdvertisement::kAllSupported);
 DeviceLayer::PlatformMgr().UnlockChipStack();impl_->info.windowOpen=error==CHIP_NO_ERROR;return error==CHIP_NO_ERROR;
}
void MatterService::closePairing(){if(!impl_->info.started)return;DeviceLayer::PlatformMgr().LockChipStack();chip::Server::GetInstance().GetCommissioningWindowManager().CloseCommissioningWindow();DeviceLayer::PlatformMgr().UnlockChipStack();}
std::optional<double> MatterService::takeSetpoint(){return impl_->bridge.takeSetpoint();}
std::optional<bool> MatterService::takeEnabled(){return impl_->bridge.takeEnabled();}
}
#endif
