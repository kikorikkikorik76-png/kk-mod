#pragma once

#include <Geode/Geode.hpp>

// Настройки читов. Сохраняются Geode и переживают перезапуск игры.
namespace cheats {
    inline bool noclip() { return geode::Mod::get()->getSavedValue<bool>("noclip", false); }
    inline bool instantRetry() { return geode::Mod::get()->getSavedValue<bool>("instant-retry", false); }
    inline bool speedhack() { return geode::Mod::get()->getSavedValue<bool>("speedhack", false); }
    inline double speed() { return geode::Mod::get()->getSavedValue<double>("speed", 0.5); }

    inline void set(std::string_view key, bool value) { geode::Mod::get()->setSavedValue<bool>(key, value); }
    inline void setSpeed(double value) { geode::Mod::get()->setSavedValue<double>("speed", value); }
}
