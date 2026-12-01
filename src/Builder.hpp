#pragma once

#include "Gameplay.hpp"

#include <Geode/Geode.hpp>

namespace builder {
    // Запускает плейтест, в котором мод сам играет и строит геймплей
    void start(gp::Settings const& settings);
    bool active();
}
