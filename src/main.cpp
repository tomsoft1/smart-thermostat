#include "Thermostat.h"
#include "FileSettings.h"
#include <iostream>
#include <sstream>
using namespace thermostat;
class ConsoleDisplay final : public Display {
public:
    void render(const State& s) override {
        std::cout << "Consigne " << s.setpoint << " C | ";
        if (s.measurement) std::cout << s.measurement->temperature << " C | " << s.measurement->humidity << " % | ";
        std::cout << "sonde=" << s.sensorOnline << " demande=" << s.heatingRequested
                  << " relais=" << s.relayOn << " (simulation)\n";
    }
};
class SimulatedRelay final : public Relay {
public: void write(bool on) override { on_ = on; }
private: bool on_ = false;
};
#ifndef PIO_UNIT_TESTING
int main(int argc, char** argv) {
    Controller controller;
    FileSettings settings(argc > 1 ? argv[1] : ".settings");
    if (auto value = settings.load()) controller.setSetpoint(*value);
    ConsoleDisplay display; SimulatedRelay relay;
    uint32_t now = 0;
    std::cout << "Thermostat simule — temps virtuel, aucun materiel commande.\n"
                 "t <C> <%> : mesure | r <pas> : molette | w <secondes> : avancer\n"
                 "b : menu | q : quitter. Une mesure doit etre renouvelee toutes les 5 s.\n";
    std::string line;
    while (true) {
        relay.write(controller.state().relayOn); display.render(controller.state());
        if (!std::getline(std::cin, line)) break;
        std::istringstream input(line); char command = 0; input >> command;
        if (command == 'q') break;
        if (command == 't') { double t, h; if (input >> t >> h) controller.sample({t,h,now},now); }
        else if (command == 'r') { int steps; if (input >> steps) {
            controller.rotate(steps); controller.tick(now);
            if (!settings.save(controller.state().setpoint)) std::cerr << "Echec de sauvegarde\n";
        }}
        else if (command == 'w') { unsigned seconds; if (input >> seconds && seconds <= 86400) { now += seconds*1000; controller.tick(now); }}
        else if (command == 'b') std::cout << "Menu : consigne via r ; reglages materiels disponibles apres validation de la carte.\n";
    }
}
#endif
