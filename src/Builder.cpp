#include "Builder.hpp"

#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/ObjectToolbox.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr std::array<char const*, builder::STYLE_COUNT> NAMES = { "Mix", "Outline", "Pixel", "Chains", "Any" };

    // Кадры, по началу имени которых отбираем декор
    std::vector<std::string> prefixes(int style) {
        switch (style) {
            case 1: return { "blockOutline_" };
            case 2: return { "pixelart_" };
            case 3: return { "chain" };
            default: return { "blockOutline_", "pixelart_", "chain" };
        }
    }

    bool startsWith(std::string const& text, std::string const& prefix) {
        return text.compare(0, prefix.size(), prefix) == 0;
    }

    // Объекты без хитбокса, подходящие под стиль
    std::vector<int> buildPool(int style) {
        std::vector<int> pool;
        auto toolbox = ObjectToolbox::sharedState();
        auto list = prefixes(style);
        for (auto const& [key, frame] : toolbox->m_allKeys) {
            if (key <= 0) continue;
            bool match = false;
            if (style == 4) {
                // Любой декор: отсеиваем служебные кадры
                match = !frame.empty() && !startsWith(frame, "edit") && !startsWith(frame, "gj_")
                    && !startsWith(frame, "square_") && !startsWith(frame, "portal") && !startsWith(frame, "particle");
            } else {
                for (auto const& prefix : list) {
                    if (startsWith(frame, prefix)) match = true;
                }
            }
            if (!match) continue;

            auto object = GameObject::createWithKey(key);
            if (!object || object->m_objectType != GameObjectType::Decoration || object->m_isTrigger) continue;
            auto size = object->getContentSize();
            if (size.width > 70.f || size.height > 70.f || size.width < 8.f) continue;
            pool.push_back(key);
        }
        // Для режима Any хватит нескольких десятков, чтобы вид был цельным
        if (style == 4 && pool.size() > 80) {
            std::vector<int> picked;
            size_t step = pool.size() / 80;
            for (size_t i = 0; i < pool.size(); i += step) picked.push_back(pool[i]);
            pool = picked;
        }
        return pool;
    }

    bool isOurs(GameObject* object, std::vector<std::string> const& all) {
        auto frame = std::string(ObjectToolbox::sharedState()->intKeyToFrame(object->m_objectID));
        for (auto const& prefix : all) {
            if (startsWith(frame, prefix)) return true;
        }
        return false;
    }
}

namespace builder {
    char const* styleName(int style) {
        return NAMES[std::clamp(style, 0, STYLE_COUNT - 1)];
    }

    Result run(int style, int density) {
        Result result;
        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_objects) {
            result.error = "Editor is not open";
            return result;
        }

        auto pool = buildPool(style);
        result.poolSize = static_cast<int>(pool.size());
        if (pool.empty()) {
            result.error = "No decor objects found for this style";
            return result;
        }

        // Блоки: нет хитбокса или синий. Шипы: красный прямоугольник. Пилы: красный круг
        decor::Grid grid;
        auto ours = prefixes(0);
        for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!object || object->m_isTrigger) continue;
            auto type = object->m_objectType;
            auto rect = object->getObjectRect();

            if (type == GameObjectType::Hazard) {
                bool saw = object->m_objectRadius > 0.f;
                float r = saw ? object->m_objectRadius : 0.f;
                int x0 = static_cast<int>(std::floor((rect.getMinX() - r * 0.f) / 30.f));
                int x1 = static_cast<int>(std::floor((rect.getMaxX() - 0.01f) / 30.f));
                int y0 = static_cast<int>(std::floor(rect.getMinY() / 30.f));
                int y1 = static_cast<int>(std::floor((rect.getMaxY() - 0.01f) / 30.f));
                for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) grid.addHazard(x, y);
                result.hazards++;
                continue;
            }

            bool block = type == GameObjectType::Solid || type == GameObjectType::Slope;
            if (type == GameObjectType::Decoration) {
                // Декор-блок без хитбокса: похож на клетку и не наш
                auto size = object->getContentSize();
                block = size.width >= 28.f && size.height >= 28.f && !isOurs(object, ours)
                    && object->getScaleX() > 0.5f && object->getScaleY() > 0.5f;
            }
            if (!block) continue;

            int x0 = static_cast<int>(std::floor(rect.getMinX() / 30.f + 0.5f));
            int x1 = static_cast<int>(std::floor(rect.getMaxX() / 30.f - 0.5f));
            int y0 = static_cast<int>(std::floor(rect.getMinY() / 30.f + 0.5f));
            int y1 = static_cast<int>(std::floor(rect.getMaxY() / 30.f - 0.5f));
            if (x1 - x0 > 200 || y1 - y0 > 200) continue;
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) grid.addBlock(x, y);
            result.blocks++;
        }
        if (result.blocks == 0) {
            result.error = "No blocks found in the level";
            return result;
        }

        decor::Options options;
        options.density = density;
        options.seed = static_cast<unsigned>(std::time(nullptr));
        auto items = decor::plan(grid, options);

        for (auto const& item : items) {
            int key = pool[item.pick % pool.size()];
            auto object = editor->createObject(key, CCPoint(item.x * 30.f + 15.f, item.y * 30.f + 15.f), true);
            if (!object) continue;
            if (item.rotation != 0) object->setRotation(static_cast<float>(item.rotation));
            if (item.flipX) object->setFlipX(true);
            if (item.flipY) object->setFlipY(true);
            if (item.scale != 1.f) object->setScale(item.scale);
            // Фон уходит назад, остальное чуть позади блоков
            if (item.zone == decor::Zone::Background) object->m_zLayer = ZLayer::B4;
            else object->m_zLayer = ZLayer::B2;
            result.placed++;
        }
        if (editor->m_editorUI) editor->m_editorUI->updateButtons();
        return result;
    }
}
