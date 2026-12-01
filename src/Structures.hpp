#pragma once

#include "Assets.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>

#include <string>

// Структуры в редакторе: метки START/STOP, стыковка и автосборка
namespace structures {
    bool isStart(GameObject* object);
    bool isStop(GameObject* object);
    // Ставит блок START или STOP в клетку, куда указывает position
    GameObject* createMarker(LevelEditorLayer* editor, bool start, cocos2d::CCPoint position);
    // Сохраняет выделенную структуру, возвращает её имя
    geode::Result<std::string, std::string> upload(LevelEditorLayer* editor, std::string const& category, int difficulty);
    // Ставит структуру к последнему STOP, а без него в центр экрана
    cocos2d::CCArray* insert(LevelEditorLayer* editor, assets::Asset const& asset);
    // Добавляет случайную структуру режима последнего портала
    geode::Result<void, std::string> buildNext(
        LevelEditorLayer* editor, cocos2d::CCArray* added, std::string& lastName, int difficulty
    );
}
