#pragma once

#include <Geode/Geode.hpp>

#include <optional>
#include <string>
#include <vector>

// Библиотека кусков геймплея
namespace assets {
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
    };

    // Сначала встроенные, потом сохранённые пользователем
    std::vector<Asset> load();
    // Возвращает имя нового ассета или пустую строку, если не удалось сохранить
    std::string add(std::string const& category, std::string const& objects, Marks marks);
    bool remove(std::string const& category, std::string const& name);
    // Вся библиотека одним текстом (для экспорта)
    std::string exportText();
}
