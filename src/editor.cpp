#include "BuilderMenu.hpp"
#include "Ui.hpp"

#include <Geode/modify/EditorPauseLayer.hpp>

using namespace geode::prelude;

namespace {
    // Ищем стандартную кнопку по функции, которую она вызывает
    CCMenuItem* findItem(CCNode* root, SEL_MenuHandler selector) {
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

        auto size = CCDirector::get()->getWinSize();
        auto node = ui::panel({ 150.f, 28.f }, ui::BACKGROUND, ui::ACCENT, 1.5f);
        auto label = CCLabelBMFont::create("Gameplay Builder", "bigFont.fnt");
        label->limitLabelWidth(136.f, .5f, .1f);
        label->setPosition({ 75.f, 14.f });
        node->addChild(label);

        auto button = CCMenuItemSpriteExtra::create(node, this, menu_selector(KKEditorPause::onBuilder));

        auto resume = findItem(this, menu_selector(EditorPauseLayer::onResume));
        if (resume && resume->getParent()) {
            // Поднимаем Resume и встаём на его место, перед Save and Play
            auto parent = resume->getParent();
            auto position = resume->getPosition();
            resume->setPositionY(position.y + 36.f);
            button->setPosition(position);
            parent->addChild(button);
        }
        else {
            auto menu = CCMenu::create();
            menu->setPosition({ 0.f, 0.f });
            button->setPosition({ size.width * .25f, size.height / 2.f });
            menu->addChild(button);
            this->addChild(menu, 10);
        }
    }

    void onBuilder(CCObject*) {
        BuilderMenu::create(this)->show();
    }
};
