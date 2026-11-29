#include "WifiSetup.h"
#include "SimulatedWifi.h"
#include <iostream>
#include <cstdlib>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)
static void chooseCharacter(WifiSetup& ui,char c){ui.rotate((c-' ')-ui.selection());ui.press();}
static void chooseAction(WifiSetup& ui,int index){ui.rotate(index-ui.selection());ui.press();}
static void openNetworks(WifiSetup& ui,uint32_t now){ui.press();CHECK(ui.page()==WifiSetup::Page::Settings);ui.press();CHECK(ui.page()==WifiSetup::Page::Scanning);ui.tick(now);CHECK(ui.page()==WifiSetup::Page::Networks);}
class HangingWifi : public WifiService {
public:
 void scan(uint32_t) override{s=WifiStatus::Scanning;}
 void connect(const WifiNetwork&,const std::string&,uint32_t) override{s=WifiStatus::Connecting;}
 void cancel() override{s=WifiStatus::Idle;}
 void tick(uint32_t) override{}
 WifiStatus status() const override{return s;}
 const std::vector<WifiNetwork>& networks() const override{return list;}
 std::string connectedSsid() const override{return {};}
 bool simulated() const override{return true;}
 WifiStatus s=WifiStatus::Idle;std::vector<WifiNetwork> list;
};
int main(){
 SimulatedWifi service;WifiSetup ui(service);
 CHECK(!ui.rotate(1));openNetworks(ui,1000);CHECK(service.networks().size()==3);
 ui.press();CHECK(ui.page()==WifiSetup::Page::Password);CHECK(ui.passwordLength()==0);
 // Wrap backwards reaches cancellation without traversing the full alphabet.
 ui.rotate(-1);CHECK(ui.choice()=="[ Annuler ]");ui.press();CHECK(ui.page()==WifiSetup::Page::Networks);
 ui.press();chooseAction(ui,96);CHECK(ui.page()==WifiSetup::Page::Password);CHECK(ui.help()=="Au moins 8 caracteres");
 chooseCharacter(ui,' ');chooseCharacter(ui,'~');CHECK(ui.passwordLength()==2);
 chooseAction(ui,95);CHECK(ui.passwordLength()==1);
 chooseAction(ui,95);CHECK(ui.passwordLength()==0);
 for(char c:std::string("thermostat"))chooseCharacter(ui,c);
 CHECK(ui.body()=="thermostat");CHECK(ui.passwordLength()==10);
 chooseAction(ui,96);CHECK(ui.page()==WifiSetup::Page::Connecting);CHECK(ui.passwordLength()==0);
 ui.tick(2300);CHECK(ui.page()==WifiSetup::Page::Result);CHECK(service.status()==WifiStatus::Connected);
 CHECK(ui.body().find("Connexion reussie")!=std::string::npos);
 ui.press();ui.rotate(1);ui.press();CHECK(ui.page()==WifiSetup::Page::Home);
 // Wrong credentials fail, clear secret, and permit retry.
 openNetworks(ui,3200);ui.press();for(int i=0;i<8;i++)chooseCharacter(ui,'x');chooseAction(ui,96);
 ui.tick(4500);CHECK(ui.page()==WifiSetup::Page::Result);CHECK(ui.body().find("Echec")!=std::string::npos);
 ui.press();ui.rotate(1);ui.press();
 openNetworks(ui,5400);ui.rotate(2);ui.press();CHECK(ui.page()==WifiSetup::Page::Connecting);
 ui.tick(6700);CHECK(ui.page()==WifiSetup::Page::Result);CHECK(service.status()==WifiStatus::Connected);
 CHECK(service.connectedSsid()=="Invite ouvert (demo)");
 // Bounds and cancelled secrets.
 ui.press();ui.rotate(1);ui.press();openNetworks(ui,7600);ui.press();
 for(int i=0;i<65;i++)chooseCharacter(ui,'a');CHECK(ui.passwordLength()==63);
 chooseAction(ui,97);CHECK(ui.passwordLength()==0);CHECK(ui.page()==WifiSetup::Page::Networks);
 // Empty scans offer rescan/back, and timeouts are bounded across clock rollover.
 HangingWifi stalled;WifiSetup timeout(stalled);timeout.tick(0xfffffff0u);timeout.press();timeout.press();
 timeout.tick(uint32_t(0xfffffff0u+15001));CHECK(timeout.page()==WifiSetup::Page::Result);
 HangingWifi empty;WifiSetup noNetworks(empty);noNetworks.press();noNetworks.press();empty.s=WifiStatus::Ready;noNetworks.tick(1);
 CHECK(noNetworks.body()=="Aucun reseau trouve");CHECK(noNetworks.choice()=="> Relancer la recherche <");
 noNetworks.rotate(1);noNetworks.press();CHECK(noNetworks.page()==WifiSetup::Page::Settings);
 // Cancel while scanning/connecting.
 noNetworks.press();noNetworks.press();CHECK(noNetworks.page()==WifiSetup::Page::Settings);
 std::cout<<"Wi-Fi encoder workflow checks passed\n";
}
