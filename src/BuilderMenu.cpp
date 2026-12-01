#include "BuilderMenu.hpp"
#include "Builder.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

using namespace geode::prelude;

namespace {
    constexpr std::array<char const*, 10> DIFFICULTY_NAMES = {
        "Easy", "Normal", "Hard", "Harder", "Insane", "Easy Demon",
        "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"
    };
    constexpr std::array<char const*, gp::MODE_COUNT> MODE_NAMES = {
        "Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Swing"
    };
    constexpr float WIDTH = 380.f;
    constexpr float HEIGHT = 290.f;

    int savedInt(char const* key, int fallback) {
        return static_cast<int>(Mod::get()->getSavedValue<int64_t>(key, fallback));
    }
}

BuilderMenu* BuilderMenu::create(EditorPauseLayer* pause) {
    auto popup = new BuilderMenu();
    if (popup->init(pause)) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool BuilderMenu::init(EditorPauseLayer* pause) {
    if (!Popup::init(WIDTH, HEIGHT)) return false;
    m_pause = pause;
    this->setTitle("Gameplay Builder");

    m_content = CCNode::create();
    m_content->setContentSize(m_size);
    m_mainLayer->addChild(m_content, 1);

    this->refresh();
    return true;
}

void BuilderMenu::addButton(
    std::string const& text, CCPoint position, float width,
    char const* background, geode::Function<void()> action
) {
    auto node = ButtonSprite::create(
        text.c_str(), static_cast<int>(width) * 2, true, "bigFont.fnt", background, 44.f, .8f
    );
    node->setScale(std::min(.55f, width / node->getContentSize().width));

    auto shared = std::make_shared<geode::Function<void()>>(std::move(action));
    auto button = Button::createWithNode(
        node,
        [self = this, shared](Button*) {
            queueInMainThread([ref = Ref<BuilderMenu>(self), shared] {
                if (!ref->getParent()) return;
                (*shared)();
                if (ref->getParent()) ref->refresh();
            });
        }
    );
    button->setPosition(position);
    m_content->addChild(button);
}

void BuilderMenu::addText(std::string const& text, CCPoint position, float scale) {
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    label->setPosition(position);
    label->limitLabelWidth(WIDTH - 150.f, scale, .1f);
    m_content->addChild(label);
}

void BuilderMenu::refresh() {
    m_content->removeAllChildren();
    auto mod = Mod::get();
    int difficulty = std::clamp(savedInt("difficulty", 3), 0, 9);
    int bpm = std::clamp(savedInt("bpm", 120), 30, 400);
    int offset = std::clamp(savedInt("offset", 0), 0, 2000);

    float cx = WIDTH / 2.f;

    this->addText("Difficulty", { cx, 238.f }, .5f);
    this->addButton("<", { 50.f, 212.f }, 36.f, "GJ_button_01.png", [mod, difficulty] {
        mod->setSavedValue<int64_t>("difficulty", std::max(0, difficulty - 1));
    });
    this->addText(DIFFICULTY_NAMES[difficulty], { cx, 212.f }, .6f);
    this->addButton(">", { WIDTH - 50.f, 212.f }, 36.f, "GJ_button_01.png", [mod, difficulty] {
        mod->setSavedValue<int64_t>("difficulty", std::min(9, difficulty + 1));
    });

    this->addText("BPM of the music", { cx, 180.f }, .5f);
    this->addButton("-5", { 70.f, 154.f }, 40.f, "GJ_button_04.png", [mod, bpm] {
        mod->setSavedValue<int64_t>("bpm", std::max(30, bpm - 5));
    });
    this->addButton("-1", { 114.f, 154.f }, 36.f, "GJ_button_04.png", [mod, bpm] {
        mod->setSavedValue<int64_t>("bpm", std::max(30, bpm - 1));
    });
    this->addText(std::to_string(bpm), { cx, 154.f }, .7f);
    this->addButton("+1", { WIDTH - 114.f, 154.f }, 36.f, "GJ_button_04.png", [mod, bpm] {
        mod->setSavedValue<int64_t>("bpm", std::min(400, bpm + 1));
    });
    this->addButton("+5", { WIDTH - 70.f, 154.f }, 40.f, "GJ_button_04.png", [mod, bpm] {
        mod->setSavedValue<int64_t>("bpm", std::min(400, bpm + 5));
    });

    this->addText("First beat offset (ms)", { cx, 122.f }, .5f);
    this->addButton("-50", { 70.f, 96.f }, 44.f, "GJ_button_04.png", [mod, offset] {
        mod->setSavedValue<int64_t>("offset", std::max(0, offset - 50));
    });
    this->addButton("-10", { 118.f, 96.f }, 40.f, "GJ_button_04.png", [mod, offset] {
        mod->setSavedValue<int64_t>("offset", std::max(0, offset - 10));
    });
    this->addText(std::to_string(offset), { cx, 96.f }, .7f);
    this->addButton("+10", { WIDTH - 118.f, 96.f }, 40.f, "GJ_button_04.png", [mod, offset] {
        mod->setSavedValue<int64_t>("offset", std::min(2000, offset + 10));
    });
    this->addButton("+50", { WIDTH - 70.f, 96.f }, 44.f, "GJ_button_04.png", [mod, offset] {
        mod->setSavedValue<int64_t>("offset", std::min(2000, offset + 50));
    });

    this->addButton("Build gameplay", { cx, 46.f }, 200.f, "GJ_button_01.png", [this] { this->build(); });
}

void BuilderMenu::build() {
    auto mod = Mod::get();
    gp::Settings settings;
    settings.difficulty = std::clamp(savedInt("difficulty", 3), 0, 9);
    settings.bpm = std::clamp(savedInt("bpm", 120), 30, 400);
    settings.offset = savedInt("offset", 0) / 1000.0;
    settings.seed = static_cast<unsigned>(std::time(nullptr));

    Ref<EditorPauseLayer> pause = m_pause;
    this->onClose(nullptr);
    pause->onResume(nullptr);
    builder::start(settings);
}
