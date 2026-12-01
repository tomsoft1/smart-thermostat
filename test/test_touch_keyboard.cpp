#include "ThermostatScreen.h"
#include "SimulatedWifi.h"
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)
namespace {
int x=0,y=0;bool down=false;
lv_obj_t* find(lv_obj_t* root,const lv_obj_class_t* type){
    if(lv_obj_check_type(root,type))return root;
    for(uint32_t i=0;i<lv_obj_get_child_count(root);i++)if(auto* found=find(lv_obj_get_child(root,i),type))return found;
    return nullptr;
}
void moveTo(lv_obj_t* keyboard,const char* key){
    lv_obj_update_layout(keyboard);
    uint32_t id=0;for(;id<100;id++){const char* text=lv_buttonmatrix_get_button_text(keyboard,id);CHECK(text);if(!std::strcmp(text,key))break;}CHECK(id<100);
    const auto& area=reinterpret_cast<lv_buttonmatrix_t*>(keyboard)->button_areas[id];
    lv_area_t bounds;lv_obj_get_coords(keyboard,&bounds);
    x=bounds.x1+(area.x1+area.x2)/2;y=bounds.y1+(area.y1+area.y2)/2;
    }
void tap(lv_indev_t* input,lv_obj_t* keyboard,const char* key){
    moveTo(keyboard,key);down=true;lv_indev_read(input);down=false;lv_indev_read(input);
}
}
int main(){
    lv_init();auto* display=lv_display_create(480,480);
    std::array<uint32_t,480*40> pixels{};
    lv_display_set_buffers(display,pixels.data(),nullptr,sizeof(pixels),LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display,[](lv_display_t* d,const lv_area_t*,uint8_t*){lv_display_flush_ready(d);});
    auto* pointer=lv_indev_create();lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer,[](lv_indev_t*,lv_indev_data_t* data){data->point={x,y};data->state=down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;});
    SimulatedWifi service;WifiSetup wifi(service);ThermostatScreen screen;Controller controller;
    screen.create(lv_screen_active(),480,wifi);
    wifi.press();wifi.tick(1000);wifi.press();screen.render(controller.state());lv_obj_update_layout(lv_screen_active());
    auto* keyboard=find(lv_screen_active(),&lv_buttonmatrix_class);auto* field=find(lv_screen_active(),&lv_textarea_class);CHECK(keyboard&&field);
    CHECK(!lv_textarea_get_password_mode(field));
    auto* preview=lv_obj_get_child(lv_obj_get_parent(keyboard),-1);CHECK(lv_obj_check_type(preview,&lv_label_class));
    moveTo(keyboard,"a");down=true;lv_indev_read(pointer);
    CHECK(!lv_obj_has_flag(preview,LV_OBJ_FLAG_HIDDEN));CHECK(!std::strcmp(lv_label_get_text(preview),"a"));
    CHECK(wifi.passwordText().empty());CHECK(!std::strcmp(lv_buttonmatrix_get_button_text(keyboard,lv_buttonmatrix_get_selected_button(keyboard)),"a"));
    // Slide across multiple keys, even leave and reenter, while holding.
    moveTo(keyboard,"z");lv_indev_read(pointer);CHECK(wifi.passwordText().empty());CHECK(!std::strcmp(lv_label_get_text(preview),"z"));
    CHECK(!std::strcmp(lv_buttonmatrix_get_button_text(keyboard,lv_buttonmatrix_get_selected_button(keyboard)),"z"));
    x=0;y=0;lv_indev_read(pointer);CHECK(lv_buttonmatrix_get_selected_button(keyboard)==LV_BUTTONMATRIX_BUTTON_NONE);
    moveTo(keyboard,"e");lv_indev_read(pointer);down=false;lv_indev_read(pointer);
    CHECK(lv_obj_has_flag(preview,LV_OBJ_FLAG_HIDDEN));
    CHECK(wifi.passwordText()=="e");tap(pointer,keyboard,LV_SYMBOL_BACKSPACE);CHECK(wifi.passwordText().empty());
    moveTo(keyboard,"a");down=true;lv_indev_read(pointer);x=0;y=0;lv_indev_read(pointer);down=false;lv_indev_read(pointer);CHECK(wifi.passwordText().empty());
    tap(pointer,keyboard,"a");CHECK(wifi.passwordText()=="a");CHECK(wifi.page()==WifiSetup::Page::Password);
    tap(pointer,keyboard,"ABC");tap(pointer,keyboard,"Z");
    tap(pointer,keyboard,"123");tap(pointer,keyboard,"1");tap(pointer,keyboard,"@");
    tap(pointer,keyboard,"2/2");tap(pointer,keyboard,"~");tap(pointer,keyboard," ");
    CHECK(wifi.passwordText()=="aZ1@~ ");
    tap(pointer,keyboard,LV_SYMBOL_BACKSPACE);CHECK(wifi.passwordText()=="aZ1@~");
    tap(pointer,keyboard,"OK");CHECK(wifi.page()==WifiSetup::Page::Password);CHECK(wifi.help()=="Au moins 8 caracteres");
    tap(pointer,keyboard,LV_SYMBOL_CLOSE);CHECK(wifi.page()==WifiSetup::Page::Networks);CHECK(wifi.passwordLength()==0);CHECK(!std::strlen(lv_textarea_get_text(field)));
    wifi.press();screen.render(controller.state());
    for(char c:std::string("thermostat")){char key[]={c,0};tap(pointer,keyboard,key);}
    CHECK(wifi.passwordText()=="thermostat");CHECK(!std::strcmp(lv_textarea_get_text(field),"thermostat"));
    // Encoder movement edits the caret; it must not change the thermostat target.
    CHECK(screen.rotate(-1));CHECK(controller.state().setpoint==19);
    tap(pointer,keyboard,"OK");CHECK(wifi.page()==WifiSetup::Page::Connecting);CHECK(wifi.passwordLength()==0);CHECK(!std::strlen(lv_textarea_get_text(field)));
    wifi.tick(2300);CHECK(service.status()==WifiStatus::Connected);
    lv_deinit();std::cout<<"Touch keyboard entry, case, symbols, deletion, validation and cancellation passed\n";
}
