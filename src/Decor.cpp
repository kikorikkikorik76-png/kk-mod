#include "Decor.hpp"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <limits>

namespace decor {
    namespace {
        std::uint64_t next(std::uint64_t& state) {
            state += 0x9E3779B97F4A7C15ull;
            auto z = state;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }

        bool chance(std::uint64_t& state, double p) {
            return static_cast<double>(next(state) >> 11) / 9007199254740992.0 < p;
        }

        // Одинаков для всех клеток в окне 4x4: декор рядом выглядит однородно
        unsigned windowPick(int x, int y, unsigned seed, int zone) {
            std::uint64_t s = seed * 0x9E3779B1ull + static_cast<std::uint64_t>(x / 4 + 5000) * 0xD1B54A32D192ED03ull
                + static_cast<std::uint64_t>(y / 4 + 5000) * 0x94D049BB133111EBull + static_cast<std::uint64_t>(zone) * 77;
            return static_cast<unsigned>(next(s) >> 33);
        }
    }

    std::vector<Item> plan(Grid const& grid, Options const& o) {
        std::vector<Item> items;
        if (grid.blocks.empty()) return items;

        int minX = std::numeric_limits<int>::max();
        int minY = minX;
        int maxX = std::numeric_limits<int>::min();
        int maxY = maxX;
        for (auto k : grid.blocks) {
            int x = static_cast<int>(k >> 32);
            int y = static_cast<int>(static_cast<std::int32_t>(k & 0xFFFFFFFF));
            minX = std::min(minX, x);
            maxX = std::max(maxX, x);
            minY = std::min(minY, y);
            maxY = std::max(maxY, y);
        }
        // Поле с отступом в одну клетку, чтобы заливка обошла всё снаружи
        minX--; minY--; maxX++; maxY++;
        long long w = maxX - minX + 1;
        long long h = maxY - minY + 1;
        if (w * h > 6000000) return items;

        auto idx = [&](int x, int y) { return static_cast<size_t>(y - minY) * static_cast<size_t>(w) + static_cast<size_t>(x - minX); };

        // Что снаружи: свободные клетки, достижимые от края поля
        std::vector<char> outside(static_cast<size_t>(w * h), 0);
        std::deque<std::pair<int, int>> queue;
        queue.push_back({ minX, minY });
        outside[idx(minX, minY)] = 1;
        while (!queue.empty()) {
            auto [x, y] = queue.front();
            queue.pop_front();
            static constexpr int DX[4] = { 1, -1, 0, 0 };
            static constexpr int DY[4] = { 0, 0, 1, -1 };
            for (int d = 0; d < 4; d++) {
                int nx = x + DX[d];
                int ny = y + DY[d];
                if (nx < minX || nx > maxX || ny < minY || ny > maxY) continue;
                if (outside[idx(nx, ny)] || grid.block(nx, ny)) continue;
                outside[idx(nx, ny)] = 1;
                queue.push_back({ nx, ny });
            }
        }

        static constexpr double EDGE[3] = { .35, .6, .85 };
        static constexpr double FILL[3] = { .15, .3, .5 };
        static constexpr double BACK[3] = { .01, .025, .05 };
        int density = std::clamp(o.density, 0, 2);
        std::uint64_t rng = static_cast<std::uint64_t>(o.seed) * 0x2545F4914F6CDD1Dull + 99;

        auto add = [&](Item item) {
            if (static_cast<int>(items.size()) < o.maxItems) items.push_back(item);
        };

        for (int y = minY; y <= maxY; y++) {
            for (int x = minX; x <= maxX; x++) {
                if (grid.block(x, y) || grid.hazard(x, y)) continue;

                bool above = grid.block(x, y + 1);
                bool below = grid.block(x, y - 1);
                bool left = grid.block(x - 1, y);
                bool right = grid.block(x + 1, y);
                bool vertical = above || below;
                bool horizontal = left || right;
                bool isOutside = outside[idx(x, y)] != 0;

                Item item;
                item.x = x;
                item.y = y;

                if (vertical && horizontal) {
                    // Угол: две стороны упираются в блоки
                    if (!o.corners || !chance(rng, EDGE[density])) continue;
                    item.zone = Zone::Corner;
                    bool ceilingSide = above && !(below && ((x + y) & 1));
                    item.rotation = ceilingSide ? 180 : 0;
                    item.flipX = ceilingSide ? !left : left;
                    item.pick = windowPick(x, y, o.seed, 3);
                    add(item);
                } else if (vertical) {
                    bool ceilingSide = above && !(below && ((x + y) & 1));
                    if (ceilingSide ? !o.ceiling : !o.floor) continue;
                    if (!chance(rng, EDGE[density])) continue;
                    item.zone = ceilingSide ? Zone::Ceiling : Zone::Floor;
                    item.rotation = ceilingSide ? 180 : 0;
                    item.pick = windowPick(x, y, o.seed, ceilingSide ? 1 : 2);
                    add(item);
                } else if (horizontal) {
                    if (!o.walls || !chance(rng, EDGE[density])) continue;
                    item.zone = Zone::Wall;
                    // Основание к блоку: слева блок значит поворот на 90, справа на 270
                    bool leftSide = left && !(right && (y & 1));
                    item.rotation = leftSide ? 90 : 270;
                    item.pick = windowPick(x, y, o.seed, 4);
                    add(item);
                } else if (!isOutside) {
                    // Закрытая область из блоков
                    if (!o.fill || !chance(rng, FILL[density])) continue;
                    item.zone = Zone::Fill;
                    item.rotation = static_cast<int>(next(rng) % 4) * 90;
                    item.pick = windowPick(x, y, o.seed, 5);
                    add(item);
                } else {
                    // Фон: редкие крупные объекты глубоко позади
                    if (!o.background || !chance(rng, BACK[density])) continue;
                    item.zone = Zone::Background;
                    item.rotation = static_cast<int>(next(rng) % 4) * 90;
                    item.scale = 1.6f;
                    item.pick = windowPick(x, y, o.seed, 6);
                    add(item);
                }
            }
        }
        return items;
    }
}
