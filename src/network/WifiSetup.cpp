#include "WifiSetup.h"
#include <algorithm>
namespace thermostat {
void WifiSetup::clearPassword(){std::fill(password_.begin(),password_.end(),'\0');password_.clear();}
int WifiSetup::count() const {
    switch(page_) {
        case Page::Networks:return static_cast<int>(service_.networks().size())+2;
        case Page::Password:return characterCount+3; // erase, connect, cancel
        default:return 1;
    }
}
bool WifiSetup::rotate(int steps){
    if(page_==Page::Home)return false;
    const int n=count();selected_=static_cast<int>((static_cast<int64_t>(selected_)+steps)%n);
    if(selected_<0)selected_+=n;
    notice_.clear();return true;
}
void WifiSetup::startConnection(){
    service_.connect(network_,password_,now_);clearPassword();
    page_=Page::Connecting;started_=now_;selected_=0;
}
void WifiSetup::editPassword(const std::string& value){
    if(page_!=Page::Password)return;
    if(value.size()>63||std::any_of(value.begin(),value.end(),[](unsigned char c){return c<32||c>126;}))return;
    clearPassword();password_=value;notice_.clear();
}
void WifiSetup::submitPassword(){
    if(page_!=Page::Password)return;
    if(password_.size()<8)notice_="Au moins 8 caracteres";else startConnection();
}
void WifiSetup::cancelPassword(){
    if(page_!=Page::Password)return;
    clearPassword();notice_.clear();page_=Page::Networks;selected_=0;
}
void WifiSetup::press(){
    switch(page_) {
        case Page::Home:
            if(portal_){portal_->open();page_=Page::Portal;selected_=0;break;}
            service_.scan(now_);page_=Page::Scanning;started_=now_;selected_=0;break;
        case Page::Scanning:service_.cancel();page_=Page::Home;break;
        case Page::Networks:{
            int size=static_cast<int>(service_.networks().size());
            if(selected_==size){service_.scan(now_);page_=Page::Scanning;started_=now_;selected_=0;}
            else if(selected_==size+1){page_=Page::Home;selected_=0;}
            else if(selected_>=0 && selected_<size){network_=service_.networks()[selected_];clearPassword();notice_.clear();selected_=0;
                if(network_.secured)page_=Page::Password;else startConnection();}
            break;}
        case Page::Password:
            if(selected_<characterCount){
                if(password_.size()<63)password_+=static_cast<char>(' '+selected_);
                else notice_="Maximum : 63 caracteres";
            }else if(selected_==characterCount){if(!password_.empty())password_.pop_back();}
            else if(selected_==characterCount+1){
                submitPassword();
            }else {cancelPassword();}
            break;
        case Page::Connecting:service_.cancel();page_=Page::Networks;selected_=0;break;
        case Page::Result:page_=Page::Home;selected_=0;break;
        case Page::Portal:portal_->close();page_=Page::Home;selected_=0;break;
    }
}
void WifiSetup::tick(uint32_t now){
    now_=now;service_.tick(now);
    if(page_==Page::Portal && !portal_->active()){page_=Page::Home;selected_=0;}
    if(page_==Page::Scanning){
        if(service_.status()==WifiStatus::Ready){page_=Page::Networks;selected_=0;}
        else if(service_.status()==WifiStatus::Failed || uint32_t(now-started_)>15000){service_.cancel();page_=Page::Result;notice_="Recherche impossible";}
    }else if(page_==Page::Connecting){
        if(service_.status()==WifiStatus::Connected){page_=Page::Result;notice_="Connexion reussie";}
        else if(service_.status()==WifiStatus::Failed || uint32_t(now-started_)>20000){service_.cancel();page_=Page::Result;notice_="Echec de connexion\nVerifier le mot de passe";}
    }
}
std::string WifiSetup::title() const {
    switch(page_){
        case Page::Portal:return "CONNEXION";case Page::Scanning:return "RECHERCHE WI-FI";
        case Page::Networks:return "CHOISIR LE WI-FI";case Page::Password:return "MOT DE PASSE";
        case Page::Connecting:return "CONNEXION";case Page::Result:return "WI-FI";default:return "";}
}
std::string WifiSetup::body() const {
    switch(page_){
        case Page::Portal:{
            if(!service_.connectedSsid().empty()){
                auto host=service_.localHostname();return "Deja connecte au Wi-Fi\n"+service_.connectedSsid()+"\nhttp://"+(host.empty()?"thermostat":host)+".local";
            }
            return "Wi-Fi : "+portal_->networkName()+"\nSans mot de passe\n"+portal_->address();
        }
        case Page::Scanning:return "Recherche des reseaux...";
        case Page::Networks:return service_.networks().empty()?"Aucun reseau trouve":"Tourner pour parcourir\n"+std::to_string(service_.networks().size())+" reseaux disponibles";
        case Page::Password:return password_.empty()?"Votre mot de passe":password_;
        case Page::Connecting:return network_.ssid+"\nConnexion en cours...";
        case Page::Result:return notice_+(notice_=="Connexion reussie"?"\n"+service_.connectedSsid():"");
        default:return "";
    }
}
std::string WifiSetup::choice() const {
    switch(page_){
        case Page::Portal:return portal_->accessCode();
        case Page::Networks:{int n=static_cast<int>(service_.networks().size());
            if(selected_==n)return "> Relancer la recherche <";
            if(selected_==n+1)return "> Retour <";
            const auto& network=service_.networks()[selected_];
            return network.ssid+"\n"+std::to_string(network.rssi)+" dBm / "+(network.secured?"protege":"ouvert");}
        case Page::Password:
            if(selected_==characterCount)return "< Effacer";
            if(selected_==characterCount+1)return "[ Se connecter ]";
            if(selected_==characterCount+2)return "[ Annuler ]";
            return selected_==0?"[ ESPACE ]":"[ "+std::string(1,static_cast<char>(' '+selected_))+" ]";
        case Page::Connecting:case Page::Scanning:return "[ Annuler ]";
        case Page::Result:return "[ Retour au thermostat ]";
        default:return "";
    }
}
std::string WifiSetup::help() const {
    if(page_==Page::Portal){
        const uint32_t remaining=portal_?portal_->remainingSeconds():0;
        if(remaining>0){
            const uint32_t minutes=(remaining+59)/60;
            return "Session : "+std::to_string(minutes)+" min\nAppuyer : retour au thermostat";
        }
        return "Code navigateur - 4 chiffres\nAppuyer : retour au thermostat";
    }
    if(!notice_.empty() && page_==Page::Password)return notice_;
    if(page_==Page::Password)return std::to_string(password_.size())+"/63 - appuyer";
    return std::string("Tourner / appuyer")+(service_.simulated()?"\nWi-Fi simule sur ordinateur":"");
}
std::string WifiSetup::wheelToken(int offset) const {
 int index=(selected_+offset+98)%98;
 if(index==95)return "DEL";if(index==96)return "OK";if(index==97)return "X";
 if(index==0)return "SP";return std::string(1,static_cast<char>(' '+index));
}
bool WifiSetup::scrollable() const {return page_==Page::Networks;}
std::string WifiSetup::option(int relative) const {
 if(!scrollable())return choice();
 const int n=count();int index=(selected_+relative)%n;if(index<0)index+=n;
 const int size=static_cast<int>(service_.networks().size());
 if(index==size)return "Nouvelle recherche";
 if(index==size+1)return "Retour au thermostat";
 return service_.networks()[index].ssid;
}

}
