#include "Builder.hpp"

#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

#include <memory>
#include <unordered_map>

using namespace geode::prelude;

namespace {
    struct Run {
        std::unique_ptr<gp::Director> director;
        std::unordered_map<int, Ref<GameObject>> portals;
        double endTime = 0.0;
        bool pressed = false;
        bool finishing = false;
        int portalsLeft = 0;
    };
    std::unique_ptr<Run> s_run;

    gp::Mode modeOf(PlayerObject* p) {
        if (p->m_isShip) return gp::Mode::Ship;
        if (p->m_isBird) return gp::Mode::Ufo;
        if (p->m_isBall) return gp::Mode::Ball;
        if (p->m_isDart) return gp::Mode::Wave;
        if (p->m_isRobot) return gp::Mode::Robot;
        if (p->m_isSpider) return gp::Mode::Spider;
        if (p->m_isSwing) return gp::Mode::Swing;
        return gp::Mode::Cube;
    }

    void place(LevelEditorLayer* editor, std::vector<gp::Hazard> const& hazards) {
        for (auto const& h : hazards) {
            auto object = editor->createObject(h.id, CCPoint(h.x, h.y), true);
            if (object && h.flipY) object->setFlipY(true);
        }
    }

    // Строит всё, что осталось, и закрывает запуск
    void conclude(LevelEditorLayer* editor) {
        if (!s_run) return;
        auto run = std::move(s_run);
        std::vector<gp::Hazard> hazards;
        run->director->finish(hazards);
        place(editor, hazards);
        editor->m_editorUI->updateButtons();
        Notification::create(
            fmt::format(
                "Built: {} obstacles, {} wall blocks, {} portals, {} clicks",
                run->director->hazardsPlaced(), run->director->wallsPlaced(), run->director->portalsPlaced() - run->director->portalsRemoved(),
                run->director->presses()
            ),
            NotificationIcon::Success
        )->show();
    }
}

namespace builder {
    bool active() { return s_run != nullptr; }

    void start(gp::Settings const& settings) {
        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_editorUI) return;

        s_run = std::make_unique<Run>();
        s_run->director = std::make_unique<gp::Director>(settings);

        // Музыка: плейтест идёт до её конца
        auto length = FMODAudioEngine::get()->getMusicLengthMS(0);
        s_run->endTime = length > 0 ? length / 1000.0 : 0.0;

        if (editor->m_playbackMode == PlaybackMode::Playing) editor->m_editorUI->onStopPlaytest(nullptr);
        editor->m_editorUI->onPlaytest(nullptr);
    }
}

class $modify(KKBuilderLayer, LevelEditorLayer) {
    void postUpdate(float dt) {
        LevelEditorLayer::postUpdate(dt);
        if (!s_run || s_run->finishing || m_playbackMode != PlaybackMode::Playing || !m_player1) return;

        auto player = m_player1;
        auto pos = player->getPosition();
        double time = m_gameState.m_levelTime;

        gp::Sample s;
        s.time = time;
        s.x = pos.x;
        s.y = pos.y;
        s.mini = player->m_vehicleSize < 0.9f;
        s.width = s.height = s.mini ? 18.f : 30.f;
        s.mode = modeOf(player);
        s.onGround = player->m_isOnGround;
        s.upsideDown = player->m_isUpsideDown;

        // Смерть или конец музыки: заканчиваем
        bool musicOver = s_run->endTime > 0.0 && time >= s_run->endTime - 0.05;
        if (player->m_isDead || musicOver) {
            s_run->finishing = true;
            queueInMainThread([] {
                if (auto editor = LevelEditorLayer::get(); editor && editor->m_editorUI) {
                    editor->m_editorUI->onStopPlaytest(nullptr);
                }
            });
            return;
        }

        std::vector<gp::Command> commands;
        std::vector<gp::Hazard> hazards;
        s_run->director->update(s, commands, hazards);

        for (auto const& c : commands) {
            switch (c.type) {
                case gp::Command::Type::Press:
                    this->handleButton(true, 1, true);
                    s_run->pressed = true;
                    break;
                case gp::Command::Type::Release:
                    this->handleButton(false, 1, true);
                    s_run->pressed = false;
                    break;
                case gp::Command::Type::Portal: {
                    auto object = this->createObject(c.id, CCPoint(c.x, c.y), true);
                    if (object) s_run->portals[c.handle] = object;
                    break;
                }
                case gp::Command::Type::RemovePortal: {
                    auto it = s_run->portals.find(c.handle);
                    if (it != s_run->portals.end()) {
                        this->removeObject(it->second, true);
                        s_run->portals.erase(it);
                    }
                    break;
                }
            }
        }
        // Препятствия за спиной игрока строятся сразу
        place(this, hazards);
    }
};

class $modify(KKBuilderUI, EditorUI) {
    void onStopPlaytest(CCObject* sender) {
        if (s_run && s_run->pressed) {
            m_editorLayer->handleButton(false, 1, true);
        }
        EditorUI::onStopPlaytest(sender);
        if (s_run) conclude(m_editorLayer);
    }
};
