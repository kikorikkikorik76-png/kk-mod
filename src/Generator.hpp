#pragma once

#include <string>

// Генератор структур. Не зависит от игры, поэтому проверяется отдельно.
// Структуры рассчитаны на обычную скорость (1x), обычную гравитацию и обычный размер.
namespace generator {
    constexpr int MODES = 8;
    constexpr int DIFFICULTIES = 10;
    constexpr int PER_DIFFICULTY = 200;

    struct Piece {
        // Объекты в формате самой игры
        std::string objects;
        // Точки START и STOP относительно левого нижнего угла структуры
        float startX, startY, stopX, stopY;
    };

    // mode: Cube, Ship, Ball, UFO, Wave, Robot, Spider, Swing
    // Одни и те же аргументы всегда дают одну и ту же структуру
    Piece make(int mode, int difficulty, int index);
}
