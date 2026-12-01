#pragma once

#include <Geode/Geode.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

// Библиотека кусков геймплея
namespace assets {
    // Названия сложностей: от самой лёгкой до самой трудной
    inline constexpr std::array<char const*, 10> DIFFICULTY_NAMES = {
        "Easy", "Normal", "Hard", "Harder", "Insane",
        "Easy Demon", "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"
    };

    // Выбранная сложность (0-9), запоминается между запусками
    int difficulty();
    void setDifficulty(int value);

    // Админ-версия умеет сохранять, удалять и экспортировать структуры
    constexpr bool ADMIN = true;

    // Точки стыковки относительно левого нижнего угла структуры
    struct Marks {
        cocos2d::CCPoint start;
        cocos2d::CCPoint stop;
    };

    struct Asset {
        std::string category;
        std::string name;
        // Объекты в формате самой игры
        std::string objects;
        // Встроен в мод, удалить нельзя
        bool builtIn = false;
        // Нет у структур, сохранённых без START и STOP
        std::optional<Marks> marks;
        // -1: подходит для любой сложности
        int difficulty = -1;
    };

    // Сначала встроенные, потом сохранённые пользователем
    std::vector<Asset> load();
    // Возвращает имя нового ассета или пустую строку, если не удалось сохранить
    std::string add(std::string const& category, std::string const& objects, Marks marks, int difficulty);
    // Структуры режима и сложности: свои и встроенные, затем созданные генератором
    std::vector<Asset> forSelection(std::string const& category, int difficulty);
    bool remove(std::string const& category, std::string const& name);
    // Вся библиотека одним текстом (для экспорта)
    std::string exportText();
}
