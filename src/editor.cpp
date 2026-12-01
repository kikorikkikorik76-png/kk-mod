#include "BuilderMenu.hpp"
#include "Structures.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CreateMenuItem.hpp>
#include <Geode/binding/EditButtonBar.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <vector>

using namespace geode::prelude;

namespace {
    // Номера кнопок в палитре, которых нет среди объектов игры
    constexpr int START_BUTTON = 29001;
    constexpr int STOP_BUTTON = 29002;
    // Жёлтый орб: по нему находим вкладку орбов
    constexpr int YELLOW_ORB = 36;

    // Картинка блока размером в одну клетку с надписью шрифтом игры
    CCNode* blockArt(bool start) {
        auto node = CCNode::create();
        node->setContentSize({ 30.f, 30.f });
        node->setAnchorPoint({ .5f, .5f });

        auto sprite = CCSprite::create(start ? "start-block.png"_spr : "stop-block.png"_spr);
        if (sprite) {
            sprite->setScale(30.f / sprite->getContentSize().width);
            sprite->setPosition({ 15.f, 15.f });
            node->addChild(sprite);
        }

        auto label = CCLabelBMFont::create(start ? "START" : "STOP", "bigFont.fnt");
        label->limitLabelWidth(25.f, .5f, .1f);
        label->setPosition({ 15.f, 15.5f });
        node->addChild(label);
        return node;
    }

    // Рисует блоки START и STOP поверх их объектов в редакторе
    class MarkerOverlay : public CCNode {
        LevelEditorLayer* m_editor = nullptr;
        std::vector<CCNode*> m_starts;
        std::vector<CCNode*> m_stops;

        void place(std::vector<CCNode*>& pool, size_t index, bool start, GameObject* object) {
            if (index >= pool.size()) {
                auto art = blockArt(start);
                this->addChild(art);
                pool.push_back(art);
            }
            auto art = pool[index];
            art->setVisible(true);
            art->setPosition(object->getPosition());
            art->setRotation(object->getRotation());
            // Выделенный блок слегка увеличен
            art->setScale(object->m_isSelected ? 1.15f : 1.f);
        }

    public:
        static MarkerOverlay* create(LevelEditorLayer* editor) {
            auto node = new MarkerOverlay();
            if (node->init()) {
                node->autorelease();
                node->m_editor = editor;
                node->scheduleUpdate();
                return node;
            }
            delete node;
            return nullptr;
        }

        void update(float) override {
            size_t starts = 0;
            size_t stops = 0;
            for (auto object : CCArrayExt<GameObject*>(m_editor->m_objects)) {
                if (structures::isStart(object)) this->place(m_starts, starts++, true, object);
                else if (structures::isStop(object)) this->place(m_stops, stops++, false, object);
            }
            for (size_t i = starts; i < m_starts.size(); i++) m_starts[i]->setVisible(false);
            for (size_t i = stops; i < m_stops.size(); i++) m_stops[i]->setVisible(false);
        }
    };

    // Ищем стандартную кнопку по функции, которую она вызывает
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

class $modify(KKEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;

        if (editor->m_objectLayer) {
            editor->m_objectLayer->addChild(MarkerOverlay::create(editor), 10000);
        }
        this->addMarkerButtons();
        return true;
    }

    void addMarkerButtons() {
        if (!m_createButtonBars || !m_createButtonArray) return;

        for (auto bar : CCArrayExt<EditButtonBar*>(m_createButtonBars)) {
            if (!bar->m_buttonArray) continue;

            bool orbs = false;
            for (auto node : CCArrayExt<CCNode*>(bar->m_buttonArray)) {
                auto item = typeinfo_cast<CreateMenuItem*>(node);
                if (item && item->m_objectID == YELLOW_ORB) orbs = true;
            }
            if (!orbs) continue;

            for (bool start : { true, false }) {
                // Такой же фон кнопки, как у остальных объектов палитры
                auto art = CCSprite::create(start ? "start-block.png"_spr : "stop-block.png"_spr);
                if (!art) continue;
                auto label = CCLabelBMFont::create(start ? "START" : "STOP", "bigFont.fnt");
                label->limitLabelWidth(art->getContentSize().width * .82f, 2.f, .05f);
                label->setPosition(art->getContentSize() / 2.f);
                art->addChild(label);
                art->setScale(24.f / art->getContentSize().width);
                auto sprite = ButtonSprite::create(art, 32, true, 32.f, "GJ_button_04.png", 1.f);

                auto item = CreateMenuItem::create(
                    sprite, nullptr, this, menu_selector(EditorUI::onCreateButton)
                );
                item->m_objectID = start ? START_BUTTON : STOP_BUTTON;
                m_createButtonArray->addObject(item);
                bar->m_buttonArray->addObject(item);
            }

            auto manager = GameManager::get();
            bar->loadFromItems(
                bar->m_buttonArray,
                manager->getIntGameVariable("0049"),
                manager->getIntGameVariable("0050"),
                true
            );
            break;
        }
    }

    GameObject* createObject(int objectID, CCPoint position) {
        if (objectID == START_BUTTON || objectID == STOP_BUTTON) {
            return structures::createMarker(m_editorLayer, objectID == START_BUTTON, position);
        }
        return EditorUI::createObject(objectID, position);
    }
};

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
