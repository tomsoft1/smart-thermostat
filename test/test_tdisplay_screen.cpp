#include "ui/TDisplayS3Screen.h"
#include "SimulatedWifi.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace thermostat;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failure line "<<__LINE__<<": " #x "\n";std::exit(1);}}while(0)

namespace {
class FakePortal final : public ConnectionPortal {
public:
    void open() override { active_ = true; }
    void close() override { active_ = false; }
    bool active() const override { return active_; }
    std::string address() const override { return "http://192.168.4.1"; }
    std::string accessCode() const override { return "4242"; }
    std::string networkName() const override { return "Thermostat-Test"; }
    std::string networkPassword() const override { return ""; }
private:
    bool active_ = false;
};
} // namespace

int main() {
    lv_init();
    auto* display = lv_display_create(320, 170);
    std::array<uint32_t, 320 * 40> pixels{};
    lv_display_set_buffers(display, pixels.data(), nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, [](lv_display_t* d, const lv_area_t*, uint8_t*) { lv_display_flush_ready(d); });

    SimulatedWifi service;
    FakePortal portal;
    WifiSetup wifi(service, &portal);
    TDisplayS3Screen screen;
    Controller controller;
    screen.create(lv_screen_active(), 320, wifi);
    screen.render(controller.state());

    // On Home, +/- passes through to controller.
    CHECK(wifi.page() == WifiSetup::Page::Home);
    CHECK(!screen.rotate(1));

    // Long press opens the code/portal screen.
    screen.press();
    CHECK(wifi.page() == WifiSetup::Page::Portal);
    CHECK(portal.active());
    screen.render(controller.state());

    // Single short button press on the code screen returns to Home without changing setpoint.
    CHECK(screen.rotate(-1));
    CHECK(wifi.page() == WifiSetup::Page::Home);
    CHECK(!portal.active());
    screen.render(controller.state());

    // Verify '+' button also exits the portal screen.
    screen.press();
    CHECK(wifi.page() == WifiSetup::Page::Portal);
    CHECK(screen.rotate(1));
    CHECK(wifi.page() == WifiSetup::Page::Home);
    CHECK(!portal.active());

    lv_deinit();
    std::cout << "T-Display S3 single-press portal return passed\n";
}
