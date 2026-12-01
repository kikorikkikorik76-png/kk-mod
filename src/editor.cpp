#include "BuilderMenu.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>

using namespace geode::prelude;

namespace {
    CCMenuItemSpriteExtra* findItem(CCNode* root, SEL_MenuHandler selector) {
        for (auto child : root->getChildrenExt()) {
            if (auto item = typeinfo_cast<CCMenuItemSpriteExtra*>(child)) {
                if (item->m_pfnSelector == selector) return item;
            }
            if (auto found = findItem(child, selector)) return found;
        }
        return nullptr;
    }
}

class $modify(KKEditorPause, EditorPauseLayer) {
    void customSetup() {
        EditorPauseLayer::customSetup();

        auto resume = findItem(this, menu_selector(EditorPauseLayer::onResume));
        if (!resume || !resume->getParent()) return;
        auto parent = resume->getParent();
        auto size = resume->getContentSize();

        // Та же зелёная кнопка и тот же шрифт, что у остальных, и того же размера
        auto make = [](int width, float height) {
            return ButtonSprite::create(
                "Gameplay Builder", width, true, "goldFont.fnt", "GJ_button_01.png", height, .8f
            );
        };
        int width = static_cast<int>(size.width);
        float height = size.height;
        auto sprite = make(width, height);
        auto actual = sprite->getContentSize();
        sprite = make(
            width - static_cast<int>(actual.width - size.width),
            height - (actual.height - size.height)
        );

        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(KKEditorPause::onBuilder));
        button->setScale(resume->getScale());
        button->m_baseScale = resume->getScale();

        // Расстояние между кнопками: до ближайшей кнопки под Resume
        float spacing = 0.f;
        for (auto child : parent->getChildrenExt()) {
            if (child == resume || std::abs(child->getPositionX() - resume->getPositionX()) > 5.f) continue;
            float distance = resume->getPositionY() - child->getPositionY();
            if (distance > 0.f && (spacing == 0.f || distance < spacing)) spacing = distance;
        }
        if (spacing == 0.f) spacing = size.height + 5.f;

        auto position = resume->getPosition();
        resume->setPositionY(position.y + spacing);
        button->setPosition(position);
        parent->addChild(button);
    }

    void onBuilder(CCObject*) {
        BuilderMenu::create(this)->show();
    }
};
