#include "Bot.hpp"
#include "FloatingButton.hpp"
#include "State.hpp"

#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <chrono>
#include <cmath>
#include <ctime>
#include <deque>

using namespace geode::prelude;

namespace {
    using Clock = std::chrono::steady_clock;

    // true, если в текущей попытке использовались читы (safe mode)
    bool s_tainted = false;
    // true, если safe mode сам включил тестовый режим при прохождении
    bool s_forcedTestMode = false;

    // Статистика для HUD
    struct Stats {
        std::deque<Clock::time_point> clicks;
        int totalClicks = 0;
        unsigned int ticks = 0;
        unsigned int deadTicks = 0;
        int noclipDeaths = 0;
        bool touching = false;
        bool touchedBefore = false;
        float fps = 0.f;
        Clock::time_point frame = Clock::now();
        Clock::time_point start = Clock::now();

        void resetAttempt() {
            totalClicks = 0;
            ticks = deadTicks = 0;
            noclipDeaths = 0;
            touching = touchedBefore = false;
            clicks.clear();
        }
    } s_stats;

    bool cheatsActive() {
        return cheats::on("noclip")
            || cheats::on("hitboxes")
            || cheats::speedChanged()
            || bot::isPlaying();
    }

    void updateTaint() {
        if (cheatsActive()) s_tainted = true;
    }

    // Прячет объект и возвращает как было, когда функцию выключили
    void applyHidden(CCNode* node, bool hide, bool& hiddenByUs) {
        if (!node) return;
        if (hide) {
            if (node->isVisible()) hiddenByUs = true;
            node->setVisible(false);
        }
        else if (hiddenByUs) {
            node->setVisible(true);
            hiddenByUs = false;
        }
    }

    ccColor3B rainbow(float hue) {
        auto channel = [hue](float offset) {
            return static_cast<GLubyte>(127.5f + 127.5f * std::sin(hue + offset));
        };
        return { channel(0.f), channel(2.094f), channel(4.188f) };
    }
}

class $modify(KKPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* hud = nullptr;
        float hue = 0.f;
        bool player1 = false;
        bool player2 = false;
        bool attempts = false;
        bool percent = false;
        bool progress = false;
        bool pause = false;
        bool trail1 = false;
        bool trail2 = false;
        bool wave1 = false;
        bool wave2 = false;
        bool hitboxes = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        s_tainted = false;
        s_forcedTestMode = false;
        s_stats.resetAttempt();
        s_stats.start = Clock::now();
        bot::onLevelStart(this, level);
        floating::ensure();
        return PlayLayer::init(level, dontCreateObjects);
    }

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        if (cheats::on("auto-practice") && !m_isPracticeMode) this->togglePracticeMode(true);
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
        s_stats.resetAttempt();
        bot::onReset(this);
        updateTaint();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        updateTaint();

        // Античит-объект игра "убивает" сама при старте, его не трогаем
        if (cheats::on("noclip") && object != m_anticheatSpike) {
            s_stats.touching = true;
            return;
        }

        bool testMode = m_isTestMode;
        if (s_tainted) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = testMode;

        if (!cheats::on("instant-retry") || !player || !player->m_isDead) return;

        Ref<PlayLayer> layer = this;
        queueInMainThread([layer] {
            if (PlayLayer::get() != layer.data()) return;
            if (!layer->m_player1 || !layer->m_player2) return;
            if (!layer->m_player1->m_isDead && !layer->m_player2->m_isDead) return;
            layer->resetLevel();
        });
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        this->applyVisuals();
        this->updateHud();
    }

    void applyVisuals() {
        auto f = m_fields.self();

        bool hidePlayer = cheats::on("hide-player");
        applyHidden(m_player1, hidePlayer, f->player1);
        applyHidden(m_player2, hidePlayer, f->player2);

        applyHidden(m_attemptLabel, cheats::on("hide-attempts"), f->attempts);
        bool hideProgress = cheats::on("hide-progress");
        applyHidden(m_percentageLabel, hideProgress, f->percent);
        applyHidden(m_progressBar, hideProgress, f->progress);
        if (m_uiLayer) applyHidden(m_uiLayer->m_pauseBtn, cheats::on("hide-pause"), f->pause);

        bool noTrail = cheats::on("no-trail");
        bool noWave = cheats::on("no-wave-trail");
        if (m_player1) {
            applyHidden(m_player1->m_regularTrail, noTrail, f->trail1);
            applyHidden(m_player1->m_waveTrail, noWave, f->wave1);
        }
        if (m_player2) {
            applyHidden(m_player2->m_regularTrail, noTrail, f->trail2);
            applyHidden(m_player2->m_waveTrail, noWave, f->wave2);
        }

        if (cheats::on("rainbow") && m_player1 && m_player2) {
            f->hue += .04f;
            for (auto player : { m_player1, m_player2 }) {
                player->setColor(rainbow(f->hue));
                player->setSecondColor(rainbow(f->hue + 2.f));
            }
        }

        if (m_debugDrawNode) {
            if (cheats::on("hitboxes")) {
                bool before = m_isDebugDrawEnabled;
                m_isDebugDrawEnabled = true;
                this->updateDebugDraw();
                m_isDebugDrawEnabled = before;
                m_debugDrawNode->setVisible(true);
                f->hitboxes = true;
            }
            else if (f->hitboxes) {
                m_debugDrawNode->clear();
                m_debugDrawNode->setVisible(false);
                f->hitboxes = false;
            }
        }
    }

    void updateHud() {
        auto now = Clock::now();
        float delta = std::chrono::duration<float>(now - s_stats.frame).count();
        s_stats.frame = now;
        if (delta > 0.f && delta < 1.f) {
            float current = 1.f / delta;
            s_stats.fps = s_stats.fps <= 0.f ? current : s_stats.fps * .95f + current * .05f;
        }
        while (!s_stats.clicks.empty() && now - s_stats.clicks.front() > std::chrono::seconds(1)) {
            s_stats.clicks.pop_front();
        }

        std::string text;
        auto line = [&text](std::string const& value) { text += value + "\n"; };

        if (cheats::on("hud-cheat")) line(s_tainted ? "CHEATING" : "LEGIT");
        if (cheats::on("hud-fps")) line(fmt::format("FPS: {:.0f}", s_stats.fps));
        if (cheats::on("hud-cps")) line(fmt::format("CPS: {} / Clicks: {}", s_stats.clicks.size(), s_stats.totalClicks));
        if (cheats::on("hud-attempts")) line(fmt::format("Attempt: {}", m_attempts));
        if (cheats::on("hud-jumps")) line(fmt::format("Jumps: {}", m_jumps));
        if (cheats::on("hud-percent") && !m_isPlatformer) line(fmt::format("{:.2f}%", this->getCurrentPercent()));
        if (cheats::on("hud-clock")) {
            auto time = std::time(nullptr);
            auto local = std::localtime(&time);
            if (local) line(fmt::format("{:02}:{:02}:{:02}", local->tm_hour, local->tm_min, local->tm_sec));
        }
        if (cheats::on("hud-session")) {
            auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now - s_stats.start).count();
            line(fmt::format("Session: {}:{:02}", seconds / 60, seconds % 60));
        }
        if (cheats::on("hud-noclip")) {
            double accuracy = s_stats.ticks ? 100.0 * (s_stats.ticks - s_stats.deadTicks) / s_stats.ticks : 100.0;
            line(fmt::format("Accuracy: {:.2f}% / Deaths: {}", accuracy, s_stats.noclipDeaths));
        }
        if (cheats::on("hud-bot")) {
            auto mode = bot::mode();
            line(mode == bot::Mode::Record ? "Bot: record"
                : mode == bot::Mode::Playback ? "Bot: playback" : "Bot: disabled");
        }

        auto f = m_fields.self();
        if (!f->hud) {
            if (text.empty()) return;
            auto size = CCDirector::get()->getWinSize();
            f->hud = CCLabelBMFont::create("", "bigFont.fnt");
            f->hud->setAnchorPoint({ 0.f, 1.f });
            f->hud->setPosition({ 4.f, size.height - 4.f });
            f->hud->setScale(.3f);
            f->hud->setOpacity(170);
            if (m_uiLayer) m_uiLayer->addChild(f->hud, 100);
            else this->addChild(f->hud, 100);
        }
        f->hud->setString(text.c_str());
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

    void showNewBest(bool newReward, int orbs, int diamonds, bool demonKey, bool noRetry, bool noTitle) {
        if (cheats::on("no-new-best")) return;
        PlayLayer::showNewBest(newReward, orbs, diamonds, demonKey, noRetry, noTitle);
    }

    void toggleGlitter(bool visible) {
        PlayLayer::toggleGlitter(visible && !cheats::on("no-glitter"));
    }

    void onQuit() {
        bot::onQuit();
        PlayLayer::onQuit();
    }
};

class $modify(KKGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (!bot::onButton(this, down, button, isPlayer1)) return;
        if (down && button == 1 && PlayLayer::get()) {
            s_stats.clicks.push_back(Clock::now());
            s_stats.totalClicks++;
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processQueuedButtons(float dt, bool clearInputQueue) {
        GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
        bot::onTick(this);
        updateTaint();

        if (PlayLayer::get()) {
            // Считаем тики, когда noclip спас от смерти
            s_stats.ticks++;
            if (s_stats.touching) {
                s_stats.deadTicks++;
                if (!s_stats.touchedBefore) s_stats.noclipDeaths++;
            }
            s_stats.touchedBefore = s_stats.touching;
            s_stats.touching = false;
        }
    }

    void shakeCamera(float duration, float strength, float interval) {
        if (cheats::on("no-shake")) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }

    void lightningFlash(
        CCPoint from, CCPoint to, ccColor3B color, float lineWidth,
        float duration, int displacement, bool flash, float opacity
    ) {
        if (cheats::on("no-lightning")) return;
        GJBaseGameLayer::lightningFlash(from, to, color, lineWidth, duration, displacement, flash, opacity);
    }
};

class $modify(KKPlayer, PlayerObject) {
    void playDeathEffect() {
        if (cheats::on("no-death-effect")) return;
        PlayerObject::playDeathEffect();
    }

    void playSpawnEffect() {
        if (cheats::on("no-spawn-effect")) return;
        PlayerObject::playSpawnEffect();
    }

    void playCompleteEffect(bool noEffects, bool instant) {
        PlayerObject::playCompleteEffect(noEffects || cheats::on("no-win-effect"), instant);
    }

    void spawnCircle() {
        if (cheats::on("no-circles")) return;
        PlayerObject::spawnCircle();
    }

    void spawnDualCircle() {
        if (cheats::on("no-circles")) return;
        PlayerObject::spawnDualCircle();
    }

    void spawnPortalCircle(ccColor3B color, float startRadius) {
        if (cheats::on("no-circles")) return;
        PlayerObject::spawnPortalCircle(color, startRadius);
    }
};

class $modify(KKStreak, HardStreak) {
    void updateStroke(float dt) {
        if (cheats::on("solid-wave")) m_isSolid = true;
        if (cheats::on("thin-wave")) m_pulseSize = .4f;
        HardStreak::updateStroke(dt);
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
        static float pitch = 1.f;
        bool inLevel = PlayLayer::get() != nullptr;

        float wanted = inLevel && cheats::on("speedhack") && cheats::on("speed-audio")
            ? static_cast<float>(cheats::speed()) : 1.f;
        // Пока музыка ускорена, задаём высоту каждый кадр; потом один раз возвращаем
        if (wanted != 1.f || pitch != 1.f) {
            auto engine = FMODAudioEngine::sharedEngine();
            if (engine && engine->m_backgroundMusicChannel) {
                engine->m_backgroundMusicChannel->setPitch(wanted);
                pitch = wanted;
            }
        }

        if (inLevel && cheats::on("speedhack")) {
            dt *= static_cast<float>(cheats::speed());
        }
        CCScheduler::update(dt);
    }
};

class $modify(KKPauseLayer, PauseLayer) {
    void onQuit(CCObject* sender) {
        if (!cheats::on("confirm-quit")) return PauseLayer::onQuit(sender);

        createQuickPopup(
            "Quit", "Exit the level?", "Cancel", "Quit",
            [self = Ref<PauseLayer>(this)](FLAlertLayer*, bool yes) {
                if (yes && self->getParent()) static_cast<KKPauseLayer*>(self.data())->quitNow();
            }
        );
    }

    void quitNow() {
        PauseLayer::onQuit(nullptr);
    }
};

class $modify(KKMainMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        floating::ensure();
        return true;
    }
};
