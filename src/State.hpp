#pragma once

#include <Geode/Geode.hpp>

#include <algorithm>
#include <string>

// Настройки функций. Сохраняются Geode и переживают перезапуск игры.
namespace cheats {
    inline bool on(std::string_view key) { return geode::Mod::get()->getSavedValue<bool>(key, false); }
    inline void set(std::string_view key, bool value) { geode::Mod::get()->setSavedValue<bool>(key, value); }

    inline double speed() { return geode::Mod::get()->getSavedValue<double>("speed", 0.5); }
    inline void setSpeed(double value) {
        geode::Mod::get()->setSavedValue<double>("speed", std::clamp(value, 0.05, 5.0));
    }
    inline bool speedChanged() { return on("speedhack") && speed() != 1.0; }
}
