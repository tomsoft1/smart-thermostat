#include "WifiSetup.h"
#include "SimulatedWifi.h"
#include <iostream>
#include <cstdlib>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)
static void chooseCharacter(WifiSetup& ui,char c){ui.rotate((c-' ')-ui.selection());ui.press();}
static void chooseAction(WifiSetup& ui,int index){ui.rotate(index-ui.selection());ui.press();}
static void openNetworks(WifiSetup& ui,uint32_t now){ui.press();CHECK(ui.page()==WifiSetup::Page::Scanning);ui.tick(now);CHECK(ui.page()==WifiSetup::Page::Networks);}
class HangingWifi : public WifiService {
public:
 void scan(uint32_t) override{s=WifiStatus::Scanning;}
 void connect(const WifiNetwork&,const std::string&,uint32_t) override{s=WifiStatus::Connecting;}
 void cancel() override{s=WifiStatus::Idle;}
 void tick(uint32_t) override{}
 WifiStatus status() const override{return s;}
 const std::vector<WifiNetwork>& networks() const override{return list;}
 std::string connectedSsid() const override{return connected;}
 std::string localHostname() const override{return hostname;}
 bool simulated() const override{return true;}
 std::string connected,hostname;
 WifiStatus s=WifiStatus::Idle;std::vector<WifiNetwork> list;
};
class DemoPortal final:public ConnectionPortal {
public:
 void open() override{enabled=true;}void close() override{enabled=false;}bool active() const override{return enabled;}
 std::string address() const override{return "http://192.168.4.1";}
 std::string accessCode() const override{return "0042";}
 std::string networkName() const override{return "Thermostat-test";}
 std::string networkPassword() const override{return {};}
 uint32_t remainingSeconds() const override{return remaining;}
 bool enabled=false;
 uint32_t remaining=0;
};
int main(){
 {SimulatedWifi menus;DemoPortal portal;WifiSetup navigation(menus,&portal);
  navigation.press();CHECK(navigation.page()==WifiSetup::Page::Portal);CHECK(portal.active());CHECK(!navigation.scrollable());
  CHECK(navigation.choice()=="0042");CHECK(navigation.body().find("Sans mot de passe")!=std::string::npos);CHECK(navigation.body().find("Cle Wi-Fi")==std::string::npos);
  portal.remaining=420;CHECK(navigation.help().find("Session : 7 min")!=std::string::npos);portal.remaining=0;
  CHECK(navigation.body().find("0042")==std::string::npos);navigation.press();CHECK(!portal.active());CHECK(navigation.page()==WifiSetup::Page::Home);navigation.press();portal.close();navigation.tick(1);CHECK(navigation.page()==WifiSetup::Page::Home);
 }
 {HangingWifi connected;connected.connected="Maison";connected.hostname="thermostat-salon";DemoPortal portal;WifiSetup page(connected,&portal);
  page.press();CHECK(page.page()==WifiSetup::Page::Portal);
  CHECK(page.body().find("Deja connecte")!=std::string::npos);CHECK(page.body().find("Maison")!=std::string::npos);CHECK(page.body().find("http://thermostat-salon.local")!=std::string::npos);CHECK(page.body().find("Sans mot de passe")==std::string::npos);
  connected.connected.clear();CHECK(page.body().find("Sans mot de passe")!=std::string::npos);CHECK(page.body().find("http://192.168.4.1")!=std::string::npos);
 }
 SimulatedWifi service;WifiSetup ui(service);
 CHECK(!ui.rotate(1));openNetworks(ui,1000);CHECK(service.networks().size()==3);
 ui.press();CHECK(ui.page()==WifiSetup::Page::Password);CHECK(ui.passwordLength()==0);
 // Touch keyboard edits, validates, cancels and clears the secret.
 ui.editPassword("aB3! x");CHECK(ui.passwordText()=="aB3! x");
 ui.submitPassword();CHECK(ui.page()==WifiSetup::Page::Password);CHECK(ui.help()=="Au moins 8 caracteres");
 ui.editPassword(std::string(64,'x'));CHECK(ui.passwordText()=="aB3! x");
 ui.cancelPassword();CHECK(ui.page()==WifiSetup::Page::Networks);CHECK(ui.passwordLength()==0);
 ui.press();
 // Wrap backwards reaches cancellation without traversing the full alphabet.
 ui.rotate(-1);CHECK(ui.choice()=="[ Annuler ]");ui.press();CHECK(ui.page()==WifiSetup::Page::Networks);
 ui.press();chooseAction(ui,96);CHECK(ui.page()==WifiSetup::Page::Password);CHECK(ui.help()=="Au moins 8 caracteres");
 chooseCharacter(ui,' ');chooseCharacter(ui,'~');CHECK(ui.passwordLength()==2);
 chooseAction(ui,95);CHECK(ui.passwordLength()==1);
 chooseAction(ui,95);CHECK(ui.passwordLength()==0);
 ui.editPassword("thermostat");
 CHECK(ui.body()=="thermostat");CHECK(ui.passwordLength()==10);
 chooseAction(ui,96);CHECK(ui.page()==WifiSetup::Page::Connecting);CHECK(ui.passwordLength()==0);
 ui.tick(2300);CHECK(ui.page()==WifiSetup::Page::Result);CHECK(service.status()==WifiStatus::Connected);
 CHECK(ui.body().find("Connexion reussie")!=std::string::npos);
 ui.press();CHECK(ui.page()==WifiSetup::Page::Home);
 // Wrong credentials fail, clear secret, and permit retry.
 openNetworks(ui,3200);ui.press();for(int i=0;i<8;i++)chooseCharacter(ui,'x');chooseAction(ui,96);
 ui.tick(4500);CHECK(ui.page()==WifiSetup::Page::Result);CHECK(ui.body().find("Echec")!=std::string::npos);
 ui.press();
 openNetworks(ui,5400);ui.rotate(2);ui.press();CHECK(ui.page()==WifiSetup::Page::Connecting);
 ui.tick(6700);CHECK(ui.page()==WifiSetup::Page::Result);CHECK(service.status()==WifiStatus::Connected);
 CHECK(service.connectedSsid()=="Invite ouvert (demo)");
 // Bounds and cancelled secrets.
 ui.press();openNetworks(ui,7600);ui.press();
 for(int i=0;i<65;i++)chooseCharacter(ui,'a');CHECK(ui.passwordLength()==63);
 chooseAction(ui,97);CHECK(ui.passwordLength()==0);CHECK(ui.page()==WifiSetup::Page::Networks);
 // Empty scans offer rescan/back, and timeouts are bounded across clock rollover.
 HangingWifi stalled;WifiSetup timeout(stalled);timeout.tick(0xfffffff0u);timeout.press();
 timeout.tick(uint32_t(0xfffffff0u+15001));CHECK(timeout.page()==WifiSetup::Page::Result);
 HangingWifi empty;WifiSetup noNetworks(empty);noNetworks.press();empty.s=WifiStatus::Ready;noNetworks.tick(1);
 CHECK(noNetworks.body()=="Aucun reseau trouve");CHECK(noNetworks.choice()=="> Relancer la recherche <");
 noNetworks.rotate(1);noNetworks.press();CHECK(noNetworks.page()==WifiSetup::Page::Home);
 // Cancel while scanning/connecting.
 noNetworks.press();noNetworks.press();CHECK(noNetworks.page()==WifiSetup::Page::Home);
 std::cout<<"Wi-Fi encoder workflow checks passed\n";
}
