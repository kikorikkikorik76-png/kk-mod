#pragma once

#include <Geode/Geode.hpp>

#include <string>
#include <vector>

namespace bot {
    enum class Mode { Disabled, Record, Playback };

    // Одно нажатие или отпускание, привязанное к тику физики (а не ко времени),
    // поэтому скорость игры на макрос не влияет
    struct Input {
        unsigned int tick;
        int button;
        bool player1;
        bool down;
    };

    Mode mode();
    void setMode(Mode mode);

    // Список сохранённых ботов и выбранный бот
    std::vector<std::string> list();
    std::string selected();
    void select(std::string const& name);
    void selectOffset(int offset);
    void removeSelected();

    // События уровня
    void onLevelStart(PlayLayer* layer, GJGameLevel* level);
    void onReset(PlayLayer* layer);
    void onComplete();
    void onQuit();

    // Возвращает false, если нажатие игрока нужно проигнорировать
    bool onButton(GJBaseGameLayer* layer, bool down, int button, bool player1);
    void onTick(GJBaseGameLayer* layer);

    // true, пока игра отпускает кнопки или перезапускается по нашей команде
    void setResetting(bool value);
    bool isPlaying();
}
