#include "Generator.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace {
    constexpr int BLOCK = 1;
    constexpr int SPIKE = 8;
    constexpr int CELL = 30;

    using Table = std::array<int, generator::DIFFICULTIES>;

    struct Random {
        std::uint64_t state;
        // Число от min до max включительно (splitmix64)
        int range(int min, int max) {
            state += 0x9E3779B97F4A7C15ull;
            auto z = state;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            z ^= z >> 31;
            return min + static_cast<int>(z % static_cast<std::uint64_t>(max - min + 1));
        }
        bool chance(int percent) { return range(1, 100) <= percent; }
    };

    struct Builder {
        std::string objects;
        int minColumn = 1000000;
        int minRow = 1000000;

        void add(int id, int column, int row, bool flipped = false) {
            objects += "1," + std::to_string(id)
                + ",2," + std::to_string(column * CELL + CELL / 2)
                + ",3," + std::to_string(row * CELL + CELL / 2)
                + (flipped ? ",5,1" : "") + ";";
            minColumn = std::min(minColumn, column);
            minRow = std::min(minRow, row);
        }

        // START в колонке 0, STOP в колонке length, оба в нижнем ряду
        generator::Piece finish(int length) {
            return {
                objects,
                static_cast<float>(-minColumn * CELL), static_cast<float>(-minRow * CELL),
                static_cast<float>((length - minColumn) * CELL), static_cast<float>(-minRow * CELL)
            };
        }
    };

    // Куб и робот: шипы, платформы, на демонах шип на платформе
    generator::Piece ground(Random& random, int d, bool robot) {
        constexpr Table cubeSpikes = { 1, 1, 2, 2, 2, 3, 3, 3, 3, 3 };
        constexpr Table robotSpikes = { 1, 1, 1, 2, 2, 2, 2, 3, 3, 3 };
        constexpr Table gaps = { 9, 8, 7, 7, 6, 6, 5, 5, 5, 5 };
        constexpr Table extra = { 4, 4, 3, 3, 3, 2, 2, 2, 1, 1 };

        Builder b;
        int maxSpikes = robot ? robotSpikes[d] : cubeSpikes[d];
        int gap = gaps[d] + (robot ? 1 : 0);
        int hazards = random.range(5, 8);
        int x = random.range(4, 6);

        for (int i = 0; i < hazards; i++) {
            if (random.chance(d == 0 ? 15 : 25)) {
                if (d >= 6 && random.chance(40)) {
                    for (int c = 0; c < 12; c++) b.add(BLOCK, x + c, 0);
                    b.add(SPIKE, x + 6, 1);
                    x += 12;
                }
                else {
                    int width = random.range(3, 6);
                    for (int c = 0; c < width; c++) b.add(BLOCK, x + c, 0);
                    x += width;
                }
                x += gap + 1;
            }
            else {
                // Чем выше сложность, тем чаще самые широкие группы
                int width = random.chance(d * 8) ? maxSpikes : random.range(1, maxSpikes);
                for (int c = 0; c < width; c++) b.add(SPIKE, x + c, 0);
                x += width + gap;
            }
            x += random.range(0, extra[d]);
        }
        return b.finish(x);
    }

    // Шар и паук: пол и потолок, шипы по очереди снизу и сверху
    generator::Piece flip(Random& random, int d, bool spider) {
        constexpr Table ballGaps = { 10, 9, 8, 8, 7, 7, 6, 6, 6, 5 };
        constexpr Table spiderGaps = { 8, 7, 6, 6, 5, 5, 4, 4, 3, 3 };
        constexpr Table ballSpikes = { 1, 1, 1, 1, 2, 2, 2, 2, 3, 3 };
        constexpr Table spiderSpikes = { 1, 1, 1, 2, 2, 2, 3, 3, 3, 3 };
        constexpr int CEILING = 5;

        Builder b;
        int gap = spider ? spiderGaps[d] : ballGaps[d];
        int maxSpikes = spider ? spiderSpikes[d] : ballSpikes[d];
        int hazards = random.range(6, 10);
        bool top = random.chance(50);
        int x = gap + random.range(0, 2);

        for (int i = 0; i < hazards; i++) {
            int width = random.range(1, maxSpikes);
            for (int c = 0; c < width; c++) b.add(SPIKE, x + c, top ? CEILING - 1 : 0, top);
            x += width + gap + random.range(0, d < 5 ? 3 : 1);
            top = !top;
        }
        for (int c = 0; c < x; c++) b.add(BLOCK, c, CEILING);
        return b.finish(x);
    }

    // Корабль, НЛО, волна и свинг: коридор, который плавно ходит вверх и вниз
    generator::Piece corridor(Random& random, int d, int mode) {
        constexpr Table shipOpening = { 6, 6, 5, 5, 5, 4, 4, 4, 3, 3 };
        constexpr Table otherOpening = { 6, 6, 6, 5, 5, 5, 4, 4, 4, 3 };
        constexpr Table waveOpening = { 6, 5, 5, 4, 4, 4, 3, 3, 3, 3 };
        constexpr Table flyRun = { 6, 6, 5, 5, 4, 4, 4, 3, 3, 3 };
        constexpr Table waveRun = { 4, 4, 3, 3, 3, 2, 2, 2, 2, 2 };
        constexpr Table spikeChance = { 0, 0, 0, 0, 10, 15, 20, 25, 30, 35 };
        // Высота коридора как у порталов этих режимов
        constexpr int HEIGHT = 10;
        // Все структуры начинаются и кончаются одинаково, чтобы стыковаться
        constexpr int EDGE_FLOOR = 2;
        constexpr int EDGE_OPENING = 6;
        constexpr int EDGE = 4;

        bool wave = mode == 4;
        int inner = mode == 1 ? shipOpening[d] : wave ? waveOpening[d] : otherOpening[d];
        int run = wave ? waveRun[d] : flyRun[d];
        int length = random.range(40, 76);

        std::vector<int> floor(length, EDGE_FLOOR);
        std::vector<int> opening(length, EDGE_OPENING);

        int height = EDGE_FLOOR;
        int direction = random.chance(50) ? 1 : -1;
        int steps = 0;
        int wait = run;
        for (int x = EDGE; x < length - EDGE; x++) {
            // Сужаемся и расширяемся не быстрее клетки за колонку
            int fromEdge = std::min(x - EDGE, length - EDGE - 1 - x);
            opening[x] = std::max(inner, EDGE_OPENING - 1 - fromEdge);

            // Успеваем вернуться на высоту выхода
            int left = length - EDGE - x;
            bool returning = left <= (std::abs(height - EDGE_FLOOR) + 1) * run;
            if (--wait <= 0) {
                if (returning) {
                    height += height < EDGE_FLOOR ? 1 : height > EDGE_FLOOR ? -1 : 0;
                }
                else {
                    if (steps <= 0) {
                        direction = -direction;
                        steps = random.range(1, 4);
                    }
                    height += direction;
                    steps--;
                }
                wait = run + (d < 5 ? random.range(0, 2) : random.range(0, 1));
            }
            height = std::clamp(height, 1, HEIGHT - 1 - opening[x]);
            floor[x] = height;
        }

        Builder b;
        for (int x = 0; x < length; x++) {
            int low = floor[x];
            int high = low + opening[x];
            int before = x > 0 ? floor[x - 1] : low;
            int beforeHigh = x > 0 ? floor[x - 1] + opening[x - 1] : high;
            // Края коридора без дыр на ступеньках
            for (int row = std::max(0, std::min(low, before + 1) - 1); row < low; row++) {
                b.add(BLOCK, x, row);
            }
            for (int row = high; row <= std::min(HEIGHT - 1, std::max(high, beforeHigh - 1)); row++) {
                b.add(BLOCK, x, row);
            }
        }

        // Шипы только на ровных участках, где после них остаётся проход
        int last = -10;
        for (int x = EDGE + 3; x < length - EDGE - 3; x++) {
            bool flat = floor[x - 1] == floor[x] && floor[x + 1] == floor[x]
                && opening[x - 1] == opening[x] && opening[x + 1] == opening[x];
            if (!flat || opening[x] < 4 || x - last < 7 || !random.chance(spikeChance[d])) continue;
            bool top = random.chance(50);
            b.add(SPIKE, x, top ? floor[x] + opening[x] - 1 : floor[x], top);
            last = x;
        }
        return b.finish(length);
    }
}

namespace generator {
    Piece make(int mode, int difficulty, int index) {
        int d = std::clamp(difficulty, 0, DIFFICULTIES - 1);
        Random random { static_cast<std::uint64_t>(mode) * 1000003ull
            + static_cast<std::uint64_t>(d) * 10007ull + static_cast<std::uint64_t>(index) + 1 };
        switch (mode) {
            case 0: return ground(random, d, false);
            case 5: return ground(random, d, true);
            case 2: return flip(random, d, false);
            case 6: return flip(random, d, true);
            default: return corridor(random, d, mode);
        }
    }
}
