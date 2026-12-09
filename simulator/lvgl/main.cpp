#include "ThermostatScreen.h"
#include "ui/TDisplayS3Screen.h"
#include "FileSettings.h"
#include "SimulatedWifi.h"
#include "NativeConnection.h"
#include "connection/ConnectionWifiService.h"
#include <fstream>
#include <sstream>
#include <SDL.h>
#include <iostream>
#include <string>
#include <vector>
using namespace thermostat;
struct Output {SDL_Renderer* renderer; SDL_Texture* texture;};
static void flush(lv_display_t* display, const lv_area_t* area, uint8_t* pixels) {
    auto* out=static_cast<Output*>(lv_display_get_user_data(display));
    SDL_Rect rect{area->x1,area->y1,area->x2-area->x1+1,area->y2-area->y1+1};
    SDL_UpdateTexture(out->texture,&rect,pixels,rect.w*4);
    if(lv_display_flush_is_last(display)) {SDL_RenderClear(out->renderer);SDL_RenderCopy(out->renderer,out->texture,nullptr,nullptr);SDL_RenderPresent(out->renderer);}
    lv_display_flush_ready(display);
}
static int mouseX=0,mouseY=0; static bool mouseDown=false;
static void pointerRead(lv_indev_t*, lv_indev_data_t* data) {
    data->point.x=mouseX;data->point.y=mouseY;data->state=mouseDown?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
}
int main(int argc,char** argv) {
    int size=480,width=480,height=480;bool tdisplay=false,offline=false,smoke=false,menu=false,connectionPreview=false,keyPreview=false,weatherPreview=false;int manualPreview=-1;double initialSetpoint=-1;std::string preview;
    for(int i=1;i<argc;i++){std::string arg=argv[i];if(arg=="--tdisplay"){tdisplay=true;width=320;height=170;size=320;}if(arg=="--offline")offline=true;if(arg=="--manual-on"){offline=true;manualPreview=1;}if(arg=="--manual-off"){offline=true;manualPreview=0;}if(arg=="--setpoint"&&i+1<argc)initialSetpoint=std::stod(argv[++i]);if(arg=="--weather")weatherPreview=true;if(arg=="--key-preview"){keyPreview=true;preview="password";}if(arg=="--240"){size=240;width=240;height=240;}if(arg=="--smoke")smoke=true;if(arg=="--connection")connectionPreview=true;if(arg=="--menu")menu=true;if(arg=="--wifi")preview="wifi";if(arg=="--password")preview="password";}
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)!=0){std::cerr<<SDL_GetError()<<'\n';return 1;}
    auto* window=SDL_CreateWindow("Smart Thermostat | Molette: souris / fleches | Entree: menu | +/-: ambiance | F: sonde | Espace: +60s",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,SDL_WINDOW_SHOWN);
    if(!window){std::cerr<<SDL_GetError()<<'\n';return 1;}
    auto* renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer){std::cerr<<SDL_GetError()<<'\n';return 1;}
    auto* texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,width,height);
    if(!texture){std::cerr<<SDL_GetError()<<'\n';return 1;}
    lv_init();auto* display=lv_display_create(width,height);Output output{renderer,texture};
    lv_display_set_user_data(display,&output);lv_display_set_color_format(display,LV_COLOR_FORMAT_ARGB8888);
    std::vector<uint32_t> buffer(width*40);lv_display_set_buffers(display,buffer.data(),nullptr,buffer.size()*4,LV_DISPLAY_RENDER_MODE_PARTIAL);lv_display_set_flush_cb(display,flush);
    auto* pointer=lv_indev_create();lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(pointer,pointerRead);
    Controller controller;FileSettings settings(THERMOSTAT_SETTINGS_PATH);if(auto value=settings.load())controller.setSetpoint(*value);
    if(initialSetpoint>0)controller.setSetpoint(initialSetpoint);
    ConnectionConfig initial;{std::ifstream in(THERMOSTAT_PROJECT_DIR "/.connection.json");if(in){std::stringstream text;text<<in.rdbuf();std::string error;ConnectionConfig loaded;if(mergeConfig(initial,text.str(),loaded,error))initial=loaded;}}
    ConnectionManager connections(initial,true,"http://127.0.0.1:8874","Ordinateur (simulation)");
    NativeConnection portal(connections,THERMOSTAT_PROJECT_DIR);
    if(!smoke && !portal.start()){std::cerr<<"Portail indisponible : port 8874 deja utilise ou acces refuse\n";return 1;}
    SimulatedWifi wifiFixture;ConnectionWifiService wifiService(connections,true);
    WifiSetup wifi(smoke?static_cast<WifiService&>(wifiFixture):static_cast<WifiService&>(wifiService),preview.empty()?&connections:nullptr);
    ThermostatScreen roundScreen;TDisplayS3Screen lilygoScreen;
    if(tdisplay)lilygoScreen.create(lv_screen_active(),width,wifi);else roundScreen.create(lv_screen_active(),size,wifi);
    auto screenRotate=[&](int steps){return tdisplay?lilygoScreen.rotate(steps):roundScreen.rotate(steps);};
    auto screenPress=[&](){if(tdisplay)lilygoScreen.press();else roundScreen.press();};
    auto screenRender=[&](const State& st){if(tdisplay)lilygoScreen.render(st);else roundScreen.render(st);};
    auto screenWeather=[&](const WeatherSnapshot& w){if(tdisplay)lilygoScreen.renderWeather(w);else roundScreen.renderWeather(w);};
    if(menu)screenPress();
    if(connectionPreview){wifi.press();}
    if(!preview.empty()){wifi.press();wifi.tick(1000);if(preview=="password"){wifi.press();for(char c:std::string("thermostat")){wifi.rotate((c-' ')-wifi.selection());wifi.press();}}}
    double temperature=18.6;bool online=!offline,running=true,dirty=false;uint32_t now=0,sampled=0,changed=0;
    if(online)controller.sample({temperature,52,now},now);else controller.sample({0,-1,now},now);
    if(manualPreview>=0)controller.setManualHeating(manualPreview==1);
    controller.tick(now);
    screenRender(controller.state());
    if(smoke&&keyPreview){
        lv_obj_update_layout(lv_screen_active());
        // Hold a finger on the first row to inspect the enlarged preview.
        mouseX=size*43/100;mouseY=size*49/100;mouseDown=true;lv_indev_read(pointer);
    }
    uint32_t previous=SDL_GetTicks(),started=previous;
    while(running){
        uint32_t current=SDL_GetTicks(),elapsed=current-previous;previous=current;now+=elapsed;lv_tick_inc(elapsed);
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            int steps=0;
            if(event.type==SDL_QUIT)running=false;
            if(event.type==SDL_MOUSEWHEEL)steps=event.wheel.y;
            if(event.type==SDL_MOUSEMOTION){mouseX=event.motion.x;mouseY=event.motion.y;}
            if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT){mouseX=event.button.x;mouseY=event.button.y;mouseDown=true;lv_indev_read(pointer);}
            if(event.type==SDL_MOUSEBUTTONUP && event.button.button==SDL_BUTTON_LEFT){mouseDown=false;lv_indev_read(pointer);}
            if(event.type==SDL_KEYDOWN){switch(event.key.keysym.sym){
                case SDLK_RIGHT:case SDLK_UP:steps=1;break;
                case SDLK_LEFT:case SDLK_DOWN:steps=-1;break;
                case SDLK_RETURN:screenPress();break;
                case SDLK_EQUALS:case SDLK_PLUS:case SDLK_KP_PLUS:temperature+=0.5;sampled=now-5000;break;
                case SDLK_MINUS:case SDLK_KP_MINUS:temperature-=0.5;sampled=now-5000;break;
                case SDLK_f:online=!online;if(!online)controller.sample({0,-1,now},now);else sampled=now-5000;break;
                case SDLK_SPACE:for(int i=0;i<60;i++){now+=1000;if(online)controller.sample({temperature,52,now},now);else controller.tick(now);}sampled=now;break;
                case SDLK_ESCAPE:running=false;break;default:break;}}
            if(steps && !screenRotate(steps)){if(tdisplay && !controller.state().sensorOnline)controller.setManualHeating(steps>0);else controller.rotate(steps);dirty=true;changed=now;}
        }
        if(online && uint32_t(now-sampled)>=kSampleMs){controller.sample({temperature,52,now},now);sampled=now;}
        if(auto enabled=connections.takeHeatingEnabled()){if(!controller.state().sensorOnline)controller.setManualHeating(*enabled);else controller.setEnabled(*enabled);dirty=true;changed=now;}
        if(auto mode=connections.takeMode()){controller.setMode(*mode);dirty=true;changed=now;}
        if(auto remote=connections.takeSetpoint()){controller.setSetpoint(*remote);dirty=true;changed=now;}
        controller.tick(now);connections.publishState(controller.state());wifi.tick(now);screenRender(controller.state());
        if(smoke&&weatherPreview){WeatherSnapshot demo;demo.state="ready";demo.available=true;demo.code=3;demo.temperature=12.5;demo.minimum=8;demo.maximum=14;demo.dailyAvailable=true;screenWeather(demo);}else screenWeather(connections.report().weather);
        lv_timer_handler();
        if(dirty && uint32_t(now-changed)>=1000){if(!settings.save(controller.state().setpoint))std::cerr<<"Sauvegarde impossible\n";dirty=false;}
        if(smoke && current-started>1000){
            SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);
            if(SDL_RenderReadPixels(renderer,nullptr,surface->format->format,surface->pixels,surface->pitch)!=0 || SDL_SaveBMP(surface,"build/lvgl-smoke.bmp")!=0){std::cerr<<SDL_GetError()<<'\n';return 1;}
            SDL_FreeSurface(surface);running=false;
        }
        SDL_Delay(5);
    }
    if(dirty && !settings.save(controller.state().setpoint))std::cerr<<"Sauvegarde impossible\n";
    lv_deinit();SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return 0;
}
