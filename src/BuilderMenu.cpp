#include "BuilderMenu.hpp"
#include "Builder.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>

#include <algorithm>
#include <array>
#include <memory>

using namespace geode::prelude;

namespace {
    constexpr std::array<char const*, 3> DENSITY_NAMES = { "Low", "Medium", "High" };
    constexpr float WIDTH = 380.f;
    constexpr float HEIGHT = 250.f;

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
    this->setTitle("Decor Builder");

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
    int style = std::clamp(savedInt("style", 0), 0, builder::STYLE_COUNT - 1);
    int density = std::clamp(savedInt("density", 1), 0, 2);
    float cx = WIDTH / 2.f;

    this->addText("Style", { cx, 198.f }, .5f);
    this->addButton("<", { 50.f, 172.f }, 36.f, "GJ_button_01.png", [mod, style] {
        mod->setSavedValue<int64_t>("style", (style + builder::STYLE_COUNT - 1) % builder::STYLE_COUNT);
    });
    this->addText(builder::styleName(style), { cx, 172.f }, .65f);
    this->addButton(">", { WIDTH - 50.f, 172.f }, 36.f, "GJ_button_01.png", [mod, style] {
        mod->setSavedValue<int64_t>("style", (style + 1) % builder::STYLE_COUNT);
    });

    this->addText("Amount", { cx, 136.f }, .5f);
    this->addButton("<", { 50.f, 110.f }, 36.f, "GJ_button_01.png", [mod, density] {
        mod->setSavedValue<int64_t>("density", std::max(0, density - 1));
    });
    this->addText(DENSITY_NAMES[density], { cx, 110.f }, .65f);
    this->addButton(">", { WIDTH - 50.f, 110.f }, 36.f, "GJ_button_01.png", [mod, density] {
        mod->setSavedValue<int64_t>("density", std::min(2, density + 1));
    });

    this->addButton("Decorate", { cx, 54.f }, 180.f, "GJ_button_01.png", [this] { this->build(); });
}

void BuilderMenu::build() {
    int style = std::clamp(savedInt("style", 0), 0, builder::STYLE_COUNT - 1);
    int density = std::clamp(savedInt("density", 1), 0, 2);

    Ref<EditorPauseLayer> pause = m_pause;
    this->onClose(nullptr);
    pause->onResume(nullptr);

    auto result = builder::run(style, density);
    if (!result.error.empty()) {
        Notification::create(result.error, NotificationIcon::Warning)->show();
        return;
    }
    Notification::create(
        fmt::format("Placed {} decor objects ({} blocks, {} hazards, {} in pool)",
            result.placed, result.blocks, result.hazards, result.poolSize),
        NotificationIcon::Success
    )->show();
}
