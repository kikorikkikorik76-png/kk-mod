#include "Bot.hpp"
#include "Menu.hpp"
#include "State.hpp"

#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace {
    // true, если в текущей попытке использовались читы (safe mode)
    bool s_tainted = false;
    // true, если safe mode сам включил тестовый режим при прохождении
    bool s_forcedTestMode = false;

    bool cheatsActive() {
        return cheats::noclip()
            || (cheats::speedhack() && cheats::speed() != 1.0)
            || bot::isPlaying();
    }

    void updateTaint() {
        if (cheatsActive()) s_tainted = true;
    }
}

class $modify(KKPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        s_tainted = false;
        s_forcedTestMode = false;
        bot::onLevelStart(this, level);
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void resetLevel() {
        if (s_forcedTestMode) {
            m_isTestMode = false;
            s_forcedTestMode = false;
        }

        bot::setResetting(true);
        PlayLayer::resetLevel();
        bot::setResetting(false);

        // Новая попытка с начала снова честная
        if (m_gameState.m_currentProgress == 0) s_tainted = false;
        bot::onReset(this);
        updateTaint();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        updateTaint();

        // Античит-объект игра "убивает" сама при старте, его не трогаем
        if (cheats::noclip() && object != m_anticheatSpike) return;

        bool testMode = m_isTestMode;
        if (s_tainted) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = testMode;

        if (!cheats::instantRetry() || !player || !player->m_isDead) return;

        Ref<PlayLayer> layer = this;
        queueInMainThread([layer] {
            if (PlayLayer::get() != layer.data()) return;
            if (!layer->m_player1 || !layer->m_player2) return;
            if (!layer->m_player1->m_isDead && !layer->m_player2->m_isDead) return;
            layer->resetLevel();
        });
    }

    void levelComplete() {
        updateTaint();
        // Тестовый режим: прохождение не засчитывается
        if (s_tainted && !m_isTestMode) {
            m_isTestMode = true;
            s_forcedTestMode = true;
        }
        PlayLayer::levelComplete();
        bot::onComplete();
    }

    void onQuit() {
        bot::onQuit();
        PlayLayer::onQuit();
    }
};

class $modify(KKGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (!bot::onButton(this, down, button, isPlayer1)) return;
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processQueuedButtons(float dt, bool clearInputQueue) {
        GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
        bot::onTick(this);
        updateTaint();
    }
};

class $modify(KKLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (s_tainted && PlayLayer::get()) return;
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};

class $modify(KKScheduler, cocos2d::CCScheduler) {
    void update(float dt) {
        if (cheats::speedhack() && PlayLayer::get()) {
            dt *= static_cast<float>(cheats::speed());
        }
        CCScheduler::update(dt);
    }
};

// Кнопка "KK" в паузе
class $modify(KKPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("KK"), this, menu_selector(KKPauseLayer::onKKMenu)
        );
        auto size = CCDirector::get()->getWinSize();
        button->setPosition({ size.width - 35.f, size.height - 35.f });
        menu->addChild(button);
        this->addChild(menu, 10);
    }

    void onKKMenu(CCObject*) {
        KKMenu::create()->show();
    }
};

// Кнопка "KK" в главном меню
class $modify(KKMainMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("KK"), this, menu_selector(KKMainMenu::onKKMenu)
        );
        auto size = CCDirector::get()->getWinSize();
        button->setPosition({ size.width - 35.f, size.height / 2.f });
        menu->addChild(button);
        this->addChild(menu, 10);
        return true;
    }

    void onKKMenu(CCObject*) {
        KKMenu::create()->show();
    }
};
