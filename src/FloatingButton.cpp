#include "FloatingButton.hpp"
#include "Menu.hpp"
#include "State.hpp"
#include "Ui.hpp"

#include <Geode/ui/OverlayManager.hpp>

using namespace geode::prelude;

namespace {
    constexpr float RADIUS = 19.f;
    constexpr float DRAG_THRESHOLD = 8.f;

    class FloatingButton : public CCNode, public CCTouchDelegate {
        CCPoint m_touchStart;
        CCPoint m_nodeStart;
        bool m_dragging = false;

        bool shown() {
            if (KKMenu::isOpen()) return false;
            auto layer = PlayLayer::get();
            if (!layer) return true;
            // Во время игры кнопка не мешает: видна на паузе и после прохождения
            return layer->m_isPaused || layer->m_hasCompletedLevel || cheats::on("button-in-level");
        }

        static CCPoint clamp(CCPoint point) {
            auto size = CCDirector::get()->getWinSize();
            return {
                std::clamp(point.x, RADIUS, size.width - RADIUS),
                std::clamp(point.y, RADIUS, size.height - RADIUS)
            };
        }

        bool init() override {
            if (!CCNode::init()) return false;

            auto circle = CCDrawNode::create();
            ui::circle(circle, { 0.f, 0.f }, RADIUS, ui::ACCENT);
            ui::circle(circle, { 0.f, 0.f }, RADIUS - 2.f, ui::BACKGROUND);
            this->addChild(circle);

            auto label = CCLabelBMFont::create("KK", "bigFont.fnt");
            label->setScale(.5f);
            label->setColor({ 90, 220, 255 });
            this->addChild(label);

            auto size = CCDirector::get()->getWinSize();
            this->setPosition(clamp({
                static_cast<float>(Mod::get()->getSavedValue<double>("button-x", size.width - 35.0)),
                static_cast<float>(Mod::get()->getSavedValue<double>("button-y", size.height / 2.0))
            }));

            // Приоритет выше, чем у игры и всплывающих окон
            CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -5000, true);
            return true;
        }

    public:
        static FloatingButton* create() {
            auto node = new FloatingButton();
            if (node->init()) {
                node->autorelease();
                return node;
            }
            delete node;
            return nullptr;
        }

        void visit() override {
            if (this->shown()) CCNode::visit();
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
            if (!this->shown() || !this->getParent()) return false;
            auto point = this->getParent()->convertToNodeSpace(touch->getLocation());
            if (ccpDistance(point, this->getPosition()) > RADIUS + 3.f) return false;

            m_touchStart = touch->getLocation();
            m_nodeStart = this->getPosition();
            m_dragging = false;
            this->setScale(1.12f);
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent*) override {
            auto delta = touch->getLocation() - m_touchStart;
            if (!m_dragging && ccpLength(delta) < DRAG_THRESHOLD) return;
            m_dragging = true;
            this->setPosition(clamp(m_nodeStart + delta));
        }

        void ccTouchEnded(CCTouch*, CCEvent*) override {
            this->setScale(1.f);
            if (m_dragging) {
                Mod::get()->setSavedValue<double>("button-x", this->getPositionX());
                Mod::get()->setSavedValue<double>("button-y", this->getPositionY());
                return;
            }
            queueInMainThread([] {
                if (!KKMenu::isOpen()) KKMenu::create()->show();
            });
        }

        void ccTouchCancelled(CCTouch*, CCEvent*) override {
            this->setScale(1.f);
        }
    };
}

namespace floating {
    void ensure() {
        auto overlay = OverlayManager::get();
        if (!overlay || overlay->getChildByID("kk-button"_spr)) return;

        auto button = FloatingButton::create();
        button->setID("kk-button"_spr);
        overlay->addChild(button);
    }
}
