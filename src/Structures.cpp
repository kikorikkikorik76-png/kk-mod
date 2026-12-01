#include "Structures.hpp"

#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/TextGameObject.hpp>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/random.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using namespace geode::prelude;

namespace {
    // Метки это обычные текстовые объекты игры, поэтому они сохраняются в уровне
    constexpr int TEXT_OBJECT = 914;
    constexpr char const* START_TEXT = "KK START";
    constexpr char const* STOP_TEXT = "KK STOP";

    bool isMarker(GameObject* object, char const* text) {
        if (object->m_objectID != TEXT_OBJECT) return false;
        auto textObject = typeinfo_cast<TextGameObject*>(object);
        return textObject && std::string(textObject->m_text) == text;
    }

    // Самый правый STOP в уровне
    GameObject* lastStop(LevelEditorLayer* editor) {
        GameObject* found = nullptr;
        for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!isMarker(object, STOP_TEXT)) continue;
            if (!found || object->getPositionX() > found->getPositionX()) found = object;
        }
        return found;
    }

    CCPoint screenCenter(LevelEditorLayer* editor) {
        auto size = CCDirector::get()->getWinSize();
        return editor->m_objectLayer->convertToNodeSpace({ size.width / 2.f, size.height / 2.f });
    }

    CCPoint lowerLeft(CCArray* objects) {
        CCPoint result = { 1e9f, 1e9f };
        for (auto object : CCArrayExt<GameObject*>(objects)) {
            result.x = std::min(result.x, object->getPositionX());
            result.y = std::min(result.y, object->getPositionY());
        }
        return result;
    }

    GameObject* createMarker(LevelEditorLayer* editor, char const* text, CCPoint position) {
        auto editorUI = editor->m_editorUI;
        auto data = fmt::format(
            "1,{},2,{},3,{},31,{},32,0.5;",
            TEXT_OBJECT, position.x, position.y, utils::base64::encode(std::string_view(text))
        );
        auto pasted = editorUI->pasteObjects(data, false, false);
        if (!pasted || pasted->count() == 0) return nullptr;

        auto marker = static_cast<GameObject*>(pasted->objectAtIndex(0));
        editorUI->moveObject(marker, position - marker->getPosition());
        return marker;
    }

    // Режим игры в точке: последний портал слева от неё, иначе режим старта уровня
    std::string modeAt(LevelEditorLayer* editor, float x) {
        constexpr std::array<std::pair<int, char const*>, 8> PORTALS = { {
            { 12, "Cube" }, { 13, "Ship" }, { 47, "Ball" }, { 111, "UFO" },
            { 660, "Wave" }, { 745, "Robot" }, { 1331, "Spider" }, { 1933, "Swing" }
        } };

        float best = -1e9f;
        char const* mode = nullptr;
        for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
            float position = object->getPositionX();
            if (position > x + 15.f || position < best) continue;
            for (auto const& [id, name] : PORTALS) {
                if (object->m_objectID == id) {
                    best = position;
                    mode = name;
                }
            }
        }
        if (mode) return mode;

        int start = editor->m_levelSettings ? editor->m_levelSettings->m_startMode : 0;
        if (start < 0 || start >= static_cast<int>(PORTALS.size())) start = 0;
        return PORTALS[start].second;
    }
}

namespace structures {
    GameObject* addMarkerAtCenter(LevelEditorLayer* editor, bool start) {
        auto center = screenCenter(editor);
        CCPoint position = {
            std::floor(center.x / 30.f) * 30.f + 15.f,
            std::floor(center.y / 30.f) * 30.f + 15.f
        };
        return createMarker(editor, start ? START_TEXT : STOP_TEXT, position);
    }

    Result<std::string, std::string> upload(LevelEditorLayer* editor, std::string const& category) {
        auto editorUI = editor->m_editorUI;
        auto selected = editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) return Err(std::string("Select the structure first"));

        auto body = CCArray::create();
        std::vector<GameObject*> starts;
        std::vector<GameObject*> stops;
        for (auto object : CCArrayExt<GameObject*>(selected)) {
            if (isMarker(object, START_TEXT)) starts.push_back(object);
            else if (isMarker(object, STOP_TEXT)) stops.push_back(object);
            else body->addObject(object);
        }
        if (starts.size() != 1 || stops.size() != 1) {
            return Err(std::string("Select exactly one START and one STOP"));
        }
        if (body->count() == 0) return Err(std::string("The structure is empty"));

        auto corner = lowerLeft(body);
        assets::Marks marks { starts[0]->getPosition() - corner, stops[0]->getPosition() - corner };
        std::string objects = editorUI->copyObjects(body, false, false);

        auto name = assets::add(category, objects, marks);
        if (name.empty()) return Err(std::string("Could not save the structure"));
        return Ok(name);
    }

    CCArray* insert(LevelEditorLayer* editor, assets::Asset const& asset) {
        auto editorUI = editor->m_editorUI;
        // Ищем STOP до вставки
        auto previous = lastStop(editor);

        editorUI->deselectAll();
        auto result = editorUI->pasteObjects(asset.objects, false, false);
        if (!result || result->count() == 0) return nullptr;
        auto pasted = CCArray::create();
        pasted->addObjectsFromArray(result);

        auto corner = lowerLeft(pasted);
        CCPoint offset;
        if (previous && asset.marks) {
            // START структуры встаёт точно на STOP прошлой
            offset = previous->getPosition() - (corner + asset.marks->start);
        }
        else {
            // Сдвиг на целое число клеток: высота сохраняется
            float anchor = asset.marks ? corner.x + asset.marks->start.x : corner.x;
            offset = CCPoint(std::round((screenCenter(editor).x - anchor) / 30.f) * 30.f, 0.f);
        }
        for (auto object : CCArrayExt<GameObject*>(pasted)) {
            editorUI->moveObject(object, offset);
        }

        if (asset.marks) {
            auto end = corner + offset + asset.marks->stop;
            if (previous) editorUI->deleteObject(previous, false);
            if (auto marker = createMarker(editor, STOP_TEXT, end)) pasted->addObject(marker);
        }
        return pasted;
    }

    Result<void, std::string> buildNext(LevelEditorLayer* editor, CCArray* added, std::string& lastName) {
        auto stop = lastStop(editor);
        if (!stop) return Err(std::string("Place a STOP block where building should begin"));

        float x = stop->getPositionX();
        auto mode = modeAt(editor, x);

        std::vector<assets::Asset> candidates;
        for (auto& asset : assets::load()) {
            // Структуры, которые не двигают STOP вперёд, зациклили бы сборку
            if (asset.category == mode && asset.marks && asset.marks->stop.x > asset.marks->start.x) {
                candidates.push_back(std::move(asset));
            }
        }
        if (candidates.empty()) return Err(fmt::format("No {} structures with START and STOP", mode));

        // Не ставим одну и ту же структуру два раза подряд, если есть другие
        if (candidates.size() > 1) {
            std::erase_if(candidates, [&](assets::Asset const& a) { return a.name == lastName; });
        }
        auto index = utils::random::generate<size_t>(0, candidates.size());
        auto const& chosen = candidates[std::min(index, candidates.size() - 1)];

        // Прошлый STOP удаляется при вставке, убираем его и из списка добавленных
        added->removeObject(stop);
        auto pasted = insert(editor, chosen);
        if (!pasted) return Err(std::string("Could not insert the structure"));
        added->addObjectsFromArray(pasted);
        lastName = chosen.name;
        return Ok();
    }
}
