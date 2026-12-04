#pragma once

#include <cstdint>
#include <unordered_set>
#include <vector>

// Планировщик декора на клеточной сетке 30x30. Не зависит от игры, поэтому проверяется отдельно.
namespace decor {
    enum class Zone { Ceiling, Floor, Wall, Corner, Fill, Background };

    struct Item {
        Zone zone = Zone::Floor;
        int x = 0;
        int y = 0;
        // Поворот по часовой стрелке в градусах, основание декора смотрит в сторону блока
        int rotation = 0;
        bool flipX = false;
        bool flipY = false;
        float scale = 1.f;
        // Номер для выбора объекта из набора, одинаковый для соседних клеток
        unsigned pick = 0;
    };

    struct Grid {
        // Клетки, занятые блоками (у них нет хитбокса или он синий)
        std::unordered_set<std::int64_t> blocks;
        // Клетки с шипами и пилами: декор туда не ставим
        std::unordered_set<std::int64_t> hazards;

        static std::int64_t key(int x, int y) {
            return (static_cast<std::int64_t>(x) << 32) ^ static_cast<std::uint32_t>(y);
        }
        void addBlock(int x, int y) { blocks.insert(key(x, y)); }
        void addHazard(int x, int y) { hazards.insert(key(x, y)); }
        bool block(int x, int y) const { return blocks.count(key(x, y)) > 0; }
        bool hazard(int x, int y) const { return hazards.count(key(x, y)) > 0; }
    };

    struct Options {
        // 0 мало, 1 средне, 2 много
        int density = 1;
        unsigned seed = 1;
        bool ceiling = true;
        bool floor = true;
        bool walls = true;
        bool corners = true;
        bool fill = true;
        bool background = true;
        // Защита от огромных уровней
        int maxItems = 12000;
    };

    std::vector<Item> plan(Grid const& grid, Options const& options);
}
