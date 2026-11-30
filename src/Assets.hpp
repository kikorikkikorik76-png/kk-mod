#pragma once

#include <Geode/Geode.hpp>

#include <string>
#include <vector>

// Библиотека кусков геймплея
namespace assets {
    struct Asset {
        std::string category;
        std::string name;
        // Объекты в формате самой игры
        std::string objects;
        // Встроен в мод, удалить нельзя
        bool builtIn = false;
    };

    // Сначала встроенные, потом сохранённые пользователем
    std::vector<Asset> load();
    // Возвращает имя нового ассета или пустую строку, если не удалось сохранить
    std::string add(std::string const& category, std::string const& objects);
    bool remove(std::string const& category, std::string const& name);
    // Вся библиотека одним текстом (для экспорта)
    std::string exportText();
}
