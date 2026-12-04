#pragma once

#include "Decor.hpp"

#include <Geode/Geode.hpp>

namespace builder {
    constexpr int STYLE_COUNT = 5;
    char const* styleName(int style);

    struct Result {
        int blocks = 0;
        int hazards = 0;
        int placed = 0;
        int poolSize = 0;
        std::string error;
    };

    // Разбирает уровень на блоки, шипы и пилы и расставляет декор
    Result run(int style, int density);
}
