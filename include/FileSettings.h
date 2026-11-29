#pragma once
#include "Thermostat.h"
#include <string>
namespace thermostat {
class FileSettings final : public Settings {
public:
    explicit FileSettings(std::string path) : path_(std::move(path)) {}
    std::optional<double> load() override;
    bool save(double value) override;
private: std::string path_;
};
}
