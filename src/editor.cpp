#include "BuilderMenu.hpp"
#include "Structures.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CreateMenuItem.hpp>
#include <Geode/binding/EditButtonBar.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <utility>
#include <vector>

using namespace geode::prelude;

namespace {
    // Настоящий объект игры, на котором основаны оба блока
    constexpr int BASE_OBJECT = 1;
    // Метки наших кнопок палитры
    constexpr int START_TAG = 29001;
    constexpr int STOP_TAG = 29002;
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
    struct Fields {
        // Выбранный в палитре блок: START_TAG, STOP_TAG или 0
        int chosen = 0;
        std::vector<std::pair<int, CCSprite*>> art;
    };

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
                // Кнопку строит сама игра, чтобы внутри было всё, что она ожидает
                auto item = this->getCreateBtn(BASE_OBJECT, 4);
                if (!item) continue;
                int tag = start ? START_TAG : STOP_TAG;
                item->setTag(tag);
                item->setTarget(this, menu_selector(KKEditorUI::onMarkerButton));

                // Поверх значка обычного блока кладём свой рисунок
                auto art = CCSprite::create(start ? "start-block.png"_spr : "stop-block.png"_spr);
                if (art) {
                    auto label = CCLabelBMFont::create(start ? "START" : "STOP", "bigFont.fnt");
                    label->limitLabelWidth(art->getContentSize().width * .82f, 2.f, .05f);
                    label->setPosition(art->getContentSize() / 2.f);
                    art->addChild(label);
                    art->setCascadeColorEnabled(true);
                    art->setScale(28.f / art->getContentSize().width);
                    art->setPosition(item->getContentSize() / 2.f);
                    item->addChild(art, 100);
                    m_fields->art.push_back({ tag, art });
                }

                if (!m_createButtonArray->containsObject(item)) m_createButtonArray->addObject(item);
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

    // Затемняем выбранный блок, как игра делает с обычными кнопками
    void highlightMarkers() {
        for (auto const& [tag, art] : m_fields->art) {
            bool active = m_fields->chosen == tag && m_selectedObjectIndex == BASE_OBJECT;
            art->setColor(active ? ccColor3B { 127, 127, 127 } : ccColor3B { 255, 255, 255 });
        }
    }

    void onMarkerButton(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        bool again = m_fields->chosen == tag && m_selectedObjectIndex == BASE_OBJECT;
        // Повторное нажатие снимает выбор
        m_fields->chosen = again ? 0 : tag;
        m_selectedObjectIndex = again ? 0 : BASE_OBJECT;
        this->updateCreateMenu(false);
        this->highlightMarkers();
    }

    void onCreateButton(CCObject* sender) {
        // Выбрали обычный объект: наш блок больше не выбран
        bool wasMarker = m_fields->chosen != 0;
        m_fields->chosen = 0;
        // Иначе нажатие на обычный блок после нашего считалось бы снятием выбора
        if (wasMarker) m_selectedObjectIndex = 0;
        EditorUI::onCreateButton(sender);
        this->highlightMarkers();
    }

    GameObject* createObject(int objectID, CCPoint position) {
        int chosen = m_fields->chosen;
        if (chosen != 0 && objectID == BASE_OBJECT && m_selectedObjectIndex == BASE_OBJECT) {
            return structures::createMarker(m_editorLayer, chosen == START_TAG, position);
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
