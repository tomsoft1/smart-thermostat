#include "FileSettings.h"
#include <fstream>
#include <cstdio>
namespace thermostat {
std::optional<double> FileSettings::load() {
    std::ifstream in(path_);
    double value; std::string trailing;
    if (!(in >> value) || (in >> trailing)) return {};
    Controller validator;
    if (!validator.setSetpoint(value)) return {};
    return value;
}
bool FileSettings::save(double value) {
    Controller validator;
    if (!validator.setSetpoint(value)) return false;
    const auto temporary = path_ + ".tmp";
    { std::ofstream out(temporary); out << value << '\n'; out.close(); if (!out) return false; }
    return std::rename(temporary.c_str(), path_.c_str()) == 0;
}
}
